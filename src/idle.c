/*
 * libppcemu - Idle loop detection
 *
 * Copyright (C) 2026 Techflash
 *
 * A loop whose iterations each start from the same state, and which neither
 * stores nor reads anything that can change under it, does nothing but pass
 * time until an exception takes the CPU out of it.
 */

#include <string.h>
#include <ppcemu/msr.h>
#include <ppcemu/spr.h>
#include "cache.h"
#include "decode.h"
#include "idle.h"
#include "mem.h"
#include "spr.h"
#include "tlb.h"

/* whether a load of 'len' bytes at 'ea' is sure to hit, see _do_basic_load() */
static bool load_hits(const struct _ppcemu_state *state, u32 ea, uint len) {
	const struct cacheline *line;
	u32 phys;
	bool cacheable;

	/* the host wants to see every access */
	if (state->loadstore_hook)
		return false;

	if (!(state->msr & PPCEMU_MSR_DR) ||
	    !tlb_lookup(&state->dtlb, ea >> 12, (state->msr & PPCEMU_MSR_PR) != 0, false, ea, &phys, &cacheable) || !cacheable)
		return false;

	line = &state->dcache.lines[(phys >> 5) & (state->dcache.line_count - 1)];

	return line->valid && line->tag == (phys & ~CACHE_LINE_MASK) && (phys & CACHE_LINE_MASK) + len <= CACHE_LINE_SIZE;
}

bool ppcemu_idle_safe(const struct _ppcemu_state *state, u32 inst) {
	u32 tag, base, index;

	/* the instruction has to come from the I$, or it could change at any time */
	tag = (state->pc & ~CACHE_LINE_MASK) | IFETCH_KEY(state->msr);
	if (tag != state->ifetch_tag)
		return false;

	base = INST_D_rA(inst) ? state->gpr[INST_D_rA(inst)] : 0;

	switch (INST_OPCD(inst)) {
	/* mulli, subfic, cmpli, cmpi, addic, addic., addi, addis */
	case 7: case 8: case 10: case 11: case 12: case 13: case 14: case 15:
	/* rlwimi, rlwinm, rlwnm, ori, oris, xori, xoris, andi., andis. */
	case 20: case 21: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
		return true;
	case 16: /* bc, without CTR decrement or link */
		return (INST_D_BO(inst) & 0x4) && !INST_D_LK(inst);
	case 18: /* b, without link */
		return !INST_I_LK(inst);
	case 32: /* lwz */
		return load_hits(state, base + (i32)(i16)INST_D_D(inst), 4);
	case 34: /* lbz */
		return load_hits(state, base + (i32)(i16)INST_D_D(inst), 1);
	case 40: /* lhz */
	case 42: /* lha */
		return load_hits(state, base + (i32)(i16)INST_D_D(inst), 2);
	case 31:
		break;
	default:
		return false;
	}

	index = base + state->gpr[INST_XO_rB(inst)];

	switch (INST_XO_XO(inst)) {
	/* cmp, subfc, addc, slw, cntlzw, and, cmpl, subf, andc, neg, nor */
	case 0: case 8: case 10: case 24: case 26: case 28: case 32: case 40: case 60: case 104: case 124:
	/* mullw, add, eqv, xor, orc, or, nand, srw, sraw, srawi, extsh, extsb */
	case 235: case 266: case 284: case 316: case 412: case 444: case 476: case 536: case 792: case 824: case 922: case 954:
		return true;
	case 23: /* lwzx */
		return load_hits(state, index, 4);
	case 87: /* lbzx */
		return load_hits(state, index, 1);
	case 279: /* lhzx */
	case 343: /* lhax */
		return load_hits(state, index, 2);
	default:
		return false;
	}
}

void ppcemu_idle_begin(const struct _ppcemu_state *state, struct idle_loop *loop, u32 end) {
	if (loop->backoff && end == loop->backoff_pc) {
		loop->backoff--;
		return;
	}

	loop->checking = true;
	loop->start = state->pc;
	loop->end = end;
	loop->len = 0;
	memcpy(loop->gpr, state->gpr, sizeof(loop->gpr));
	loop->cr = state->cr;
	loop->xer = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_XER)];
}

bool ppcemu_idle_unchanged(const struct _ppcemu_state *state, const struct idle_loop *loop) {
	return state->cr == loop->cr &&
	       state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_XER)] == loop->xer &&
	       !memcmp(state->gpr, loop->gpr, sizeof(loop->gpr));
}
