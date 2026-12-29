/*
 * libppcemu - Running
 *
 * Copyright (C) 2026 Techflash
 */

#define LOG_LEVEL ifetch_loglevel

#include <stdio.h>
#include <ppcemu/endian.h>
#include <ppcemu/msr.h>
#include <ppcemu/spr.h>
#include <ppcemu/state.h>
#include <ppcemu/types.h>
#include "cache.h"
#include "decode.h"
#include "exception.h"
#include "log.h"
#include "mem.h"
#include "spr.h"
#include "state.h"


#ifdef DEBUG_IFETCH
#define ifetch_debug debug
#else
static void ifetch_debug(const char *fmt, ...) {
	(void)fmt;
}
#endif

#define CORE_CYCLES_PER_INSTR 3

static enum virt2phys_err _ppcemu_fetch(struct _ppcemu_state *state, u32 *instr) {
	u32 phys, pc = state->pc, key = IFETCH_KEY(state->msr);
	u32 tag = (pc & ~CACHE_LINE_MASK) | key, page_tag = (pc & ~0xfffu) | key;
	enum virt2phys_err err;
	bool cacheable;
	struct cacheline *line;

	/* same 32-byte block as last time */
	if (likely(tag == state->ifetch_tag)) {
		*instr = ppcemu_be32_to_cpu(*(u32 *)&state->ifetch_line->data[pc & CACHE_LINE_MASK]);
		return V2P_SUCCESS;
	}

	/* same page as last time, so its translation is still good */
	if (likely(page_tag == state->ifetch_page_tag))
		phys = state->ifetch_page_phys | (pc & 0xfffu);
	else {
		err = ppcemu_virt2phys(state, pc, &phys, &cacheable, true, false);

		if (err != V2P_SUCCESS) {
			warn("Instr fetch failed @ 0x%08x due to virt2phys err %d\r\n", pc, err);
			return err;
		}

		if (!cacheable) {
			state->bus_hook((struct ppcemu_state *)state, phys, 4, instr, false);
			goto out;
		}

		state->ifetch_page_tag = page_tag;
		state->ifetch_page_phys = phys & ~0xfffu;
	}

	line = ppcemu_icache_line(&state->icache, phys);
	if (unlikely(!line->valid || line->tag != (phys & ~CACHE_LINE_MASK)))
		line = ppcemu_icache_fill(&state->icache, phys);

	state->ifetch_line = line;
	state->ifetch_tag = tag;
	*instr = *(u32 *)&line->data[pc & CACHE_LINE_MASK];

out:
	*instr = ppcemu_be32_to_cpu(*instr);
	verbose("Fetched instruction @ 0x%08x: %08x\r\n", pc, *instr);

	return V2P_SUCCESS;
}

/* advance TB/PMC1/DEC by the given number of steps' worth of core cycles */
static void advance_time(struct _ppcemu_state *state, u64 steps, bool pmc) {
	u32 dec, ticks_per_tb;
	u64 cycles, tb_delta;

	ticks_per_tb = 4 * state->c2b_mult;
	cycles = state->tb_remainder + steps * CORE_CYCLES_PER_INSTR;
	if (pmc)
		state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_PMC1)] += (u32)(steps * CORE_CYCLES_PER_INSTR);

	tb_delta = cycles / ticks_per_tb;
	state->tb_remainder = (u32)(cycles % ticks_per_tb);
	state->tb += tb_delta;

	dec = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DEC)];
	/* queue decrementer exception on underflow, if enabled */
	if (!state->dec_exception_pending)
		state->dec_exception_pending = tb_delta > dec;

	state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DEC)] = dec - (u32)tb_delta;
}

void ppcemu_time_sync(struct _ppcemu_state *state) {
	advance_time(state, state->instr_count - state->synced_count, true);
	state->synced_count = state->instr_count;
}

/* TB ticks which have elapsed since the last sync */
static u64 unsynced_ticks(const struct _ppcemu_state *state) {
	u64 cycles = state->tb_remainder + (state->instr_count - state->synced_count) * CORE_CYCLES_PER_INSTR;

	return cycles / (4 * state->c2b_mult);
}

u64 ppcemu_time_peek_tb(const struct _ppcemu_state *state) {
	return state->tb + unsynced_ticks(state);
}

u32 ppcemu_time_peek_dec(const struct _ppcemu_state *state) {
	return state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DEC)] - (u32)unsynced_ticks(state);
}

u32 ppcemu_time_peek_pmc1(const struct _ppcemu_state *state) {
	return state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_PMC1)] +
	       (u32)((state->instr_count - state->synced_count) * CORE_CYCLES_PER_INSTR);
}

/* work out when ppcemu_step() next has to look up from executing instructions */
static void schedule_next_event(struct _ppcemu_state *state) {
	u64 next, cycles, throttle;
	u32 dec;

	/* the instruction during which DEC underflows */
	dec = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DEC)];
	cycles = ((u64)dec + 1) * (4 * state->c2b_mult) - state->tb_remainder;
	next = state->instr_count + (cycles + CORE_CYCLES_PER_INSTR - 1) / CORE_CYCLES_PER_INSTR;

	if (state->sync_rt) {
		throttle = (state->instr_count | 0x3fff) + 1;
		if (throttle < next)
			next = throttle;
	}

	/* POW with no usable mode selected: keep watching HID0 */
	if (state->msr & PPCEMU_MSR_POW)
		next = state->instr_count + 1;

	atomic_store_explicit(&state->next_event, next, memory_order_seq_cst);

	/*
	 * This must come after the store: ppcemu_external_interrupt() sets the
	 * flag and then kicks, so either we see the flag here or its kick lands
	 * after our store.
	 */
	if ((atomic_load_explicit(&state->external_interrupt_pending, memory_order_seq_cst) || state->dec_exception_pending) &&
	    state->msr & PPCEMU_MSR_EE)
		ppcemu_kick(state);
}

static void check_power_state(struct _ppcemu_state *state) {
	u32 hid0;

	if (!(state->msr & PPCEMU_MSR_POW))
		return;

	hid0 = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_HID0)];
	switch (hid0 & (PPCEMU_HID0_DOZE | PPCEMU_HID0_NAP | PPCEMU_HID0_SLEEP)) {
	case PPCEMU_HID0_DOZE: {
		state->power_state = PPCEMU_POWER_STATE_DOZE;
		break;
	}
	case PPCEMU_HID0_NAP: {
		state->power_state = PPCEMU_POWER_STATE_NAP;
		break;
	}
	case PPCEMU_HID0_SLEEP: {
		state->power_state = PPCEMU_POWER_STATE_SLEEP;
		break;
	}
	default: {
		/* none or multiple selected: no low-power mode is entered */
		break;
	}
	}
	state->running = state->power_state == PPCEMU_POWER_STATE_RUN;
}

/* one step while in Doze/Nap/Sleep, no instruction runs, just time and wake events */
static void step_low_power(struct _ppcemu_state *state) {
	bool ee = state->msr & PPCEMU_MSR_EE;

	/* the timebase and decrementer are stopped in Sleep */
	if (state->power_state != PPCEMU_POWER_STATE_SLEEP)
		advance_time(state, 1, false);

	if (state->sync_rt && !(++state->idle_steps & 0x3fff))
		ppcemu_rt_throttle((struct ppcemu_state *)state);

	if (atomic_load_explicit(&state->external_interrupt_pending, memory_order_relaxed) && ee) {
		state->power_state = PPCEMU_POWER_STATE_RUN;
		state->running = true;
		ppcemu_kick(state);
		exception_fire(state, EXCEPTION_EXT);
	}
	else if (state->dec_exception_pending && ee && state->power_state != PPCEMU_POWER_STATE_SLEEP) {
		state->power_state = PPCEMU_POWER_STATE_RUN;
		state->running = true;
		ppcemu_kick(state);
		exception_fire(state, EXCEPTION_DEC);
		state->dec_exception_pending = false;
	}
}

/* everything a step may have to do after its instruction, see next_event */
static void __attribute__((noinline)) handle_events(struct _ppcemu_state *state) {
	ppcemu_time_sync(state);

	/* throttle if we're too fast */
	if (state->sync_rt && !(state->instr_count & 0x3fff))
		ppcemu_rt_throttle((struct ppcemu_state *)state);

	if (atomic_load_explicit(&state->external_interrupt_pending, memory_order_relaxed) && state->msr & PPCEMU_MSR_EE)
		exception_fire(state, EXCEPTION_EXT);
	else if (state->dec_exception_pending && state->msr & PPCEMU_MSR_EE) {
		exception_fire(state, EXCEPTION_DEC);
		state->dec_exception_pending = false;
	}

	/* an exception above clears MSR[POW], so this only enters if still set */
	check_power_state(state);

	schedule_next_event(state);
}

void ppcemu_step(struct ppcemu_state *emu) {
	struct _ppcemu_state *state;
	u32 instr;
	enum virt2phys_err err;

	state = (struct _ppcemu_state *)emu;
	if (unlikely(!state->running)) {
		if (state->ready)
			step_low_power(state);
		return;
	}

	err = _ppcemu_fetch(state, &instr);
	if (unlikely(err != V2P_SUCCESS)) {
		exception_fire(state, EXCEPTION_ISI);
		ppcemu_set_isi_info(state, err);
		return;
	}

	_ppcemu_decode_exec(state, instr);

	if (unlikely(++state->instr_count >= atomic_load_explicit(&state->next_event, memory_order_relaxed)))
		handle_events(state);
}
