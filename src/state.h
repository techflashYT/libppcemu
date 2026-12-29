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

struct _ppcemu_state {
	/* emulator state */
	bool ready;
	bool branched;
	enum ppcemu_cpu_model model;
	u32 caps;
	ppcemu_bus_hook bus_hook;
	ppcemu_loadstore_hook loadstore_hook;
	uint bus_speed_khz;
	uint c2b_mult;
	uint instr_count;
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
	enum ppcemu_cache_mode cache_mode;
	enum ppcemu_power_state power_state;
	uint idle_steps;

	/*
	 * ifetch shortcuts: the I$ line of the 32B block, and the translation of
	 * the (cacheable) page, fetched from last.  The tags are the virtual base
	 * address plus IFETCH_KEY() in the low bits.
	 */
	u32 ifetch_tag;
	struct cacheline *ifetch_line;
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

#endif /* _LIBPPCEMU_INTERNAL_STATE_H */
