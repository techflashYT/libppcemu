/*
 * libppcemu - Internal Headers - State handling
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_INTERNAL_STATE_H
#define _LIBPPCEMU_INTERNAL_STATE_H

#include <ppcemu/state.h>
#include <ppcemu/types.h>
#include <stdatomic.h>
#include <stdbool.h>
#include "cache.h"
#include "tlb.h"
#include "types.h"
#include "spr.h"

/*
 * 32-bit hosts pay heavily for atomic 64-bit accesses, while 64-bit ones are
 * faster with a single value to check after each instruction.
 */
#if UINTPTR_MAX == 0xffffffffu && !defined(__x86_64__) /* x32 has cheap ones */
#define SPLIT_NEXT_EVENT
#endif

struct _ppcemu_state {
	/* emulator state */
	bool ready;
	bool running; /* ready, and not in a low-power mode */
	bool branched;
	enum ppcemu_cpu_model model;
	u32 caps;
	ppcemu_bus_hook bus_hook;
	ppcemu_loadstore_hook loadstore_hook;
	uint bus_speed_khz;
	uint c2b_mult;
	u64 instr_count;
	/*
	 * Once instr_count reaches this, ppcemu_step() has something to do besides
	 * executing instructions.  Also written by ppcemu_external_interrupt(),
	 * which may be called from another thread.
	 */
#ifdef SPLIT_NEXT_EVENT
	/*
	 * An atomic 64-bit load is slow on these hosts, so only this thread touches
	 * next_event, and other threads set 'kicked' instead.
	 */
	u64 next_event;
	atomic_bool kicked;
#else
	atomic_uint_fast64_t next_event;
#endif
	/* TB, DEC and PMC1 are only current as of this instr_count, see ppcemu_time_sync() */
	u64 synced_count;
	u64 tb;
	struct cache icache;
	struct cache dcache;
	struct micro_tlb itlb;
	struct micro_tlb dtlb;
	u64 rt_epoch_sec;
	u64 rt_epoch_usec;
	u64 rt_epoch_tb;
	u32 tb_remainder;
	bool sync_rt;
	bool dec_exception_pending;
	atomic_bool external_interrupt_pending;
	/* see ppcemu_stop() */
	atomic_bool stop_requested;
	enum ppcemu_cache_mode cache_mode;
	enum ppcemu_power_state power_state;
	uint idle_steps;

	/*
	 * ifetch shortcuts: the decoded I$ line of the 32B block, and the translation of
	 * the (cacheable) page, fetched from last.  The tags are the virtual base
	 * address plus IFETCH_KEY() in the low bits.
	 */
	u32 ifetch_tag;
	struct decoded_insn *ifetch_block;
	u32 ifetch_page_tag;
	u32 ifetch_page_phys;

	/* CPU state */
	u32 gpr[32];
	union {
		u64 u64;
		u32 u32[2];
		float ps[2];
		double dblPrec;
	} fpr[32];
	/* the 750CL register file has distinct internal PS and double formats */
	bool fpr_is_ps[32];
	/* ps1 of each FPR which currently holds a double, as that leaves it alone */
	u32 fpr_ps1[32];
	u32 fpcsr;
	u32 cr;
	u32 pc;
	u32 msr;
	u32 sprs[MAX_SPR_COUNT];
	u32 sr[16];
	bool reserve;
	u32 reserve_addr;

	/* Write-Gather Pipe state */
	u8 wgp_buf[32];
	uint cur_wgp_idx;
};

void ppcemu_rt_throttle(struct ppcemu_state *state);

/* make TB, DEC and PMC1 current: required before writing them or reading them in the guest */
void ppcemu_time_sync(struct _ppcemu_state *state);
/* the current values, without modifying any state, so usable from other threads */
u64 ppcemu_time_peek_tb(const struct _ppcemu_state *state);
u32 ppcemu_time_peek_dec(const struct _ppcemu_state *state);
u32 ppcemu_time_peek_pmc1(const struct _ppcemu_state *state);

/* have the current (or next) step re-evaluate interrupts, power state and timers */
static __inline__ void ppcemu_kick(struct _ppcemu_state *state) {
#ifdef SPLIT_NEXT_EVENT
	atomic_store_explicit(&state->kicked, true, memory_order_seq_cst);
#else
	atomic_store_explicit(&state->next_event, 0, memory_order_seq_cst);
#endif
}

/* replaces any earlier kick, so whatever could have sent one must be checked after this */
static __inline__ void ppcemu_set_next_event(struct _ppcemu_state *state, u64 next) {
#ifdef SPLIT_NEXT_EVENT
	state->next_event = next;
	atomic_store_explicit(&state->kicked, false, memory_order_seq_cst);
#else
	atomic_store_explicit(&state->next_event, next, memory_order_seq_cst);
#endif
}

/* the instr_count to act at, 0 after a kick */
static __inline__ u64 ppcemu_next_event(struct _ppcemu_state *state) {
#ifdef SPLIT_NEXT_EVENT
	return atomic_load_explicit(&state->kicked, memory_order_relaxed) ? 0 : state->next_event;
#else
	return atomic_load_explicit(&state->next_event, memory_order_relaxed);
#endif
}

#endif /* _LIBPPCEMU_INTERNAL_STATE_H */
