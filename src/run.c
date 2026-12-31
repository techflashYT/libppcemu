/*
 * libppcemu - Running
 *
 * Copyright (C) 2026 Techflash
 */

#define LOG_LEVEL ifetch_loglevel

#include <stdio.h>
#include <ppcemu/endian.h>
#include <ppcemu/msr.h>
#include <ppcemu/run.h>
#include <ppcemu/spr.h>
#include <ppcemu/state.h>
#include <ppcemu/types.h>
#include "cache.h"
#include "decode.h"
#include "exception.h"
#include "idle.h"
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

/* a fetch which needs a translation, an I$ fill, or the bus */
static const struct decoded_insn *__attribute__((noinline)) _ppcemu_fetch_miss(struct _ppcemu_state *state,
										struct decoded_insn *uncached,
										enum virt2phys_err *err) {
	u32 phys, pc = state->pc, key = IFETCH_KEY(state->msr);
	u32 page_tag = (pc & ~0xfffu) | key, raw;
	bool cacheable;
	struct cacheline *line;
	uint slot;

	/* same page as last time, so its translation is still good */
	if (likely(page_tag == state->ifetch_page_tag))
		phys = state->ifetch_page_phys | (pc & 0xfffu);
	else {
		*err = ppcemu_virt2phys(state, pc, &phys, &cacheable, true, false);

		if (*err != V2P_SUCCESS) {
			warn("Instr fetch failed @ 0x%08x due to virt2phys err %d\r\n", pc, *err);
			return NULL;
		}

		if (!cacheable) {
			state->bus_hook((struct ppcemu_state *)state, phys, 4, &raw, false);
			uncached->inst = ppcemu_be32_to_cpu(raw);
			uncached->handler = ppcemu_decode(uncached->inst);
			return uncached;
		}

		state->ifetch_page_tag = page_tag;
		state->ifetch_page_phys = phys & ~0xfffu;
	}

	slot = ppcemu_icache_slot(&state->icache, phys);
	line = &state->icache.lines[slot];
	if (unlikely(!line->valid || line->tag != (phys & ~CACHE_LINE_MASK)))
		ppcemu_icache_fill(&state->icache, phys);

	/* by index: getting it back from 'line' would take a division */
	state->ifetch_block = &state->icache.decoded[slot * CACHE_LINE_WORDS];
	state->ifetch_tag = (pc & ~CACHE_LINE_MASK) | key;

	return &state->ifetch_block[(pc & CACHE_LINE_MASK) >> 2];
}

/*
 * The decoded instruction at PC, or NULL if it can't be fetched.  Cached ones
 * are followed by the rest of their line, others are returned in '*uncached'.
 */
static __inline__ __attribute__((always_inline)) const struct decoded_insn *_ppcemu_fetch(struct _ppcemu_state *state,
											   struct decoded_insn *uncached,
											   enum virt2phys_err *err) {
	u32 phys, pc = state->pc, key = IFETCH_KEY(state->msr);
	u32 tag = (pc & ~CACHE_LINE_MASK) | key;
	const struct decoded_insn *insn;
	struct cacheline *line;
	uint slot;

	/* same 32-byte block as last time */
	if (likely(tag == state->ifetch_tag))
		insn = &state->ifetch_block[(pc & CACHE_LINE_MASK) >> 2];
	else {
		/* else the usual branch: another block of the same page, already in the I$ */
		phys = state->ifetch_page_phys | (pc & 0xfffu);
		slot = ppcemu_icache_slot(&state->icache, phys);
		line = &state->icache.lines[slot];
		if (likely(((pc & ~0xfffu) | key) == state->ifetch_page_tag &&
			   line->valid && line->tag == (phys & ~CACHE_LINE_MASK))) {
			state->ifetch_block = &state->icache.decoded[slot * CACHE_LINE_WORDS];
			state->ifetch_tag = tag;
			insn = &state->ifetch_block[(pc & CACHE_LINE_MASK) >> 2];
		}
		else {
			insn = _ppcemu_fetch_miss(state, uncached, err);
			if (unlikely(!insn))
				return NULL;
		}
	}

	verbose("Fetched instruction @ 0x%08x: %08x\r\n", pc, insn->inst);

	return insn;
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

/* number of steps up to and including the one during which DEC underflows */
static u64 steps_until_dec(const struct _ppcemu_state *state) {
	u64 cycles;
	u32 dec;

	dec = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DEC)];
	cycles = ((u64)dec + 1) * (4 * state->c2b_mult) - state->tb_remainder;

	return (cycles + CORE_CYCLES_PER_INSTR - 1) / CORE_CYCLES_PER_INSTR;
}

/* work out when ppcemu_step() next has to look up from executing instructions */
static void schedule_next_event(struct _ppcemu_state *state) {
	u64 next, throttle;

	/* the instruction during which DEC underflows */
	next = state->instr_count + steps_until_dec(state);

	if (state->sync_rt) {
		throttle = (state->instr_count | 0x3fff) + 1;
		if (throttle < next)
			next = throttle;
	}

	/* POW with no usable mode selected: keep watching HID0 */
	if (state->msr & PPCEMU_MSR_POW)
		next = state->instr_count + 1;

	ppcemu_set_next_event(state, next);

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

/* after an instruction: count it, and see to whatever is due */
static __inline__ void retire(struct _ppcemu_state *state) {
	if (unlikely(++state->instr_count >= ppcemu_next_event(state)))
		handle_events(state);
}

static void fetch_fault(struct _ppcemu_state *state, enum virt2phys_err err) {
	exception_fire(state, EXCEPTION_ISI);
	ppcemu_set_isi_info(state, err);
}

void ppcemu_step(struct ppcemu_state *emu) {
	struct _ppcemu_state *state;
	const struct decoded_insn *insn;
	struct decoded_insn uncached;
	enum virt2phys_err err;

	state = (struct _ppcemu_state *)emu;
	if (unlikely(!state->running)) {
		if (state->ready)
			step_low_power(state);
		return;
	}

	err = V2P_SUCCESS;
	insn = _ppcemu_fetch(state, &uncached, &err);
	if (unlikely(!insn)) {
		fetch_fault(state, err);
		return;
	}

	_ppcemu_exec(state, insn->handler, insn->inst);
	retire(state);
}

/*
 * Run up to 'n' instructions of one I$ line, stopping early on anything which
 * means the next one can't simply be taken from it.  Returns the number run.
 */
static __inline__ uint exec_line(struct _ppcemu_state *state, const struct decoded_insn *insn, uint n) {
	u32 tag = state->ifetch_tag;
	const struct decoded_insn *first = insn, *end = insn + n;

	/* only needs clearing once: the loop ends as soon as it gets set */
	state->branched = false;

	do {
		verbose("executing: 0x%08x\r\n", insn->inst);
		insn->handler(state, insn->inst);

		if (state->branched) {
			retire(state);
			return (uint)(insn - first) + 1;
		}
		state->pc += 4;
		insn++;

		if (unlikely(++state->instr_count >= ppcemu_next_event(state))) {
			handle_events(state);
			break;
		}

		/* the tag changes if the line or its translation may have */
	} while (insn != end && likely(state->ifetch_tag == tag));

	return (uint)(insn - first);
}

/* keeps the cycle count of a single skip well clear of overflowing */
#define MAX_SKIP ((u64)1 << 40)

/*
 * Do the work of up to 'max' calls of step_low_power() at once, stopping after
 * the first which can do anything besides passing time.  Returns the number done.
 */
static u64 skip_low_power(struct _ppcemu_state *state, u64 max, bool unlimited, bool *stuck) {
	bool ee, sleep, ext;
	u64 n, until;

	ee = state->msr & PPCEMU_MSR_EE;
	sleep = state->power_state == PPCEMU_POWER_STATE_SLEEP;
	ext = atomic_load_explicit(&state->external_interrupt_pending, memory_order_relaxed);

	/* time stops in Sleep, so only the host can end it */
	*stuck = !ee || (sleep && !ext);
	if (*stuck && unlimited)
		return 0;

	n = max;
	if (ee && (ext || (!sleep && state->dec_exception_pending)))
		n = 1;
	else if (ee && !sleep) {
		until = steps_until_dec(state);
		if (until < n)
			n = until;
	}

	/* don't skip past a throttle */
	if (state->sync_rt) {
		until = 0x4000 - (state->idle_steps & 0x3fff);
		if (until < n)
			n = until;
	}

	/* all but the last, which is left to step_low_power() for the wake up logic */
	if (!sleep)
		advance_time(state, n - 1, false);
	if (state->sync_rt)
		state->idle_steps += (uint)(n - 1);
	step_low_power(state);

	return n;
}

/*
 * The state is back where it was one iteration of 'len' steps ago, so account
 * for as many further iterations as fit before something else is due.
 */
static u64 skip_idle_loop(struct _ppcemu_state *state, uint len, u64 max) {
	u64 next, room;

	next = ppcemu_next_event(state);
	if (next <= state->instr_count + 1)
		return 0;

	room = next - state->instr_count - 1;
	if (max < room)
		room = max;
	room -= room % len;
	state->instr_count += room;

	return room;
}

/* iterations to leave a branch alone for, after finding its loop isn't idle */
#define IDLE_BACKOFF 64

enum ppcemu_run_result ppcemu_run(struct ppcemu_state *emu, uint64_t max_steps,
				  uint64_t *executed, uint64_t *skipped) {
	struct _ppcemu_state *state;
	struct idle_loop loop;
	enum ppcemu_run_result result;
	const struct decoded_insn *insn;
	struct decoded_insn uncached;
	enum virt2phys_err err;
	u32 pc;
	uint count, done;
	u64 ran = 0, skip = 0, left, n;
	bool stuck = false, unlimited = !max_steps;

	state = (struct _ppcemu_state *)emu;
	loop.checking = false;
	loop.backoff = 0;
	loop.backoff_pc = 0;

	for (;;) {
		if (unlikely(atomic_load_explicit(&state->stop_requested, memory_order_relaxed))) {
			atomic_store_explicit(&state->stop_requested, false, memory_order_relaxed);
			result = PPCEMU_RUN_STOPPED;
			break;
		}
		if (!unlimited && ran + skip >= max_steps) {
			result = stuck ? PPCEMU_RUN_STUCK : PPCEMU_RUN_BUDGET;
			break;
		}
		left = unlimited ? MAX_SKIP : max_steps - ran - skip;
		if (left > MAX_SKIP)
			left = MAX_SKIP;

		if (unlikely(!state->running)) {
			loop.checking = false;
			n = state->ready ? skip_low_power(state, left, unlimited, &stuck) : 0;
			if (!n) {
				result = PPCEMU_RUN_STUCK;
				break;
			}
			skip += n;
			continue;
		}

		pc = state->pc;
		err = V2P_SUCCESS;
		insn = _ppcemu_fetch(state, &uncached, &err);
		if (unlikely(!insn)) {
			ran++;
			loop.checking = false;
			fetch_fault(state, err);
			continue;
		}

		/* the rest of the line, or one at a time when each needs looking at */
		count = 1;
		if (likely(!loop.checking && insn != &uncached)) {
			count = CACHE_LINE_WORDS - ((pc & CACHE_LINE_MASK) >> 2);
			if (count > left)
				count = (uint)left;
		}

		/* look at each instruction of a suspected idle loop before running it */
		if (unlikely(loop.checking) && !ppcemu_idle_safe(state, insn->inst))
			ppcemu_idle_reject(&loop, IDLE_BACKOFF);

		done = exec_line(state, insn, count);
		ran += done;
		/* the last one run, the only one which may have branched */
		pc += (done - 1) * 4;

		if (unlikely(loop.checking)) {
			loop.len++;
			if (state->pc == loop.start) {
				loop.checking = false;
				if (!ppcemu_idle_unchanged(state, &loop))
					ppcemu_idle_reject(&loop, IDLE_BACKOFF);
				else {
					/* with interrupts off, this loop can't ever be left */
					stuck = !(state->msr & PPCEMU_MSR_EE);
					if (stuck && unlimited) {
						result = PPCEMU_RUN_STUCK;
						break;
					}
					left = unlimited ? MAX_SKIP : max_steps - ran - skip;
					skip += skip_idle_loop(state, loop.len, left < MAX_SKIP ? left : MAX_SKIP);
				}
			}
			else if (loop.len >= IDLE_MAX_LEN || state->pc < loop.start || state->pc > loop.end)
				ppcemu_idle_reject(&loop, IDLE_BACKOFF);
		}

		/*
		 * A short branch back, or to itself, may be an idle loop.  Only b and bc:
		 * a loop ending in blr or bctr would be rejected anyway, and checking
		 * one after every return from a nearby function is slow.
		 */
		if (state->branched && !loop.checking && pc - state->pc < IDLE_MAX_LEN * 4 &&
		    (INST_OPCD(insn[done - 1].inst) == 16 || INST_OPCD(insn[done - 1].inst) == 18))
			ppcemu_idle_begin(state, &loop, pc);
	}

	if (executed)
		*executed = ran;
	if (skipped)
		*skipped = skip;

	return result;
}

void ppcemu_stop(struct ppcemu_state *emu) {
	struct _ppcemu_state *state = (struct _ppcemu_state *)emu;

	atomic_store_explicit(&state->stop_requested, true, memory_order_relaxed);
	/* don't wait for the end of the I$ line */
	ppcemu_kick(state);
}
