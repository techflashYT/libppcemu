/*
 * libppcemu - PowerPC Instruction handling - Branches
 *
 * Copyright (C) 2026 Techflash
 */

#define LOG_LEVEL branch_loglevel

#include <stdio.h>
#include <ppcemu/spr.h>
#include <ppcemu/types.h>
#include "../cache.h"
#include "../cr.h"
#include "../decode.h"
#include "../state.h"
#include "../log.h"

#ifdef DEBUG_BRANCH
#define branch_debug debug
#else
static void branch_debug(const char *fmt, ...) {
	(void)fmt;
}
#endif


void do_rfi(struct _ppcemu_state *state, u32 inst) {
	u32 srr1, oldpc = state->pc;

	NO_RC();

	state->pc = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_SRR0)];
	/* TODO: mask MSR */
	/* MSR[POW] is not restored, or the CPU would go straight back to sleep */
	srr1 = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_SRR1)] & ~PPCEMU_MSR_POW;
	/* translation on -> off */
	if ((state->msr & (PPCEMU_MSR_IR | PPCEMU_MSR_DR)) && !(srr1 & (PPCEMU_MSR_IR | PPCEMU_MSR_DR)) &&
	    state->cache_mode == PPCEMU_CACHE_MODE_PERMISSIVE) {
		branch_debug("rfi doing cache wb+invalidate for permissive cache mode");
		ppcemu_dcache_writeback_all(&state->dcache);
		ppcemu_cache_invalidate_all(&state->dcache);
		ppcemu_cache_invalidate_all(&state->icache);
	}
	/* translation off -> on */
	else if (!(state->msr & (PPCEMU_MSR_IR | PPCEMU_MSR_DR)) && (srr1 & (PPCEMU_MSR_IR | PPCEMU_MSR_DR)) &&
		state->cache_mode == PPCEMU_CACHE_MODE_PERMISSIVE) {
		branch_debug("rfi doing cache wb+invalidate for permissive cache mode");
		state->msr = srr1;
		ppcemu_dcache_writeback_all(&state->dcache);
		ppcemu_cache_invalidate_all(&state->dcache);
		ppcemu_cache_invalidate_all(&state->icache);
	}
	state->msr = srr1;
	/* may unmask a pending interrupt */
	ppcemu_kick(state);

	verbose("rfi branched from 0x%08x -> 0x%08x\r\n", oldpc, state->pc);
	state->branched = true;
}

void do_branch(struct _ppcemu_state *state, u32 li, uint aa, uint lk) {
	u32 oldpc = state->pc;
	/* sign extend 24->32, but don't shift all the way back, to add back in the 2 omitted bits */
	i32 target = ((i32)(li << 8) >> 6);

	branch_debug("unconditional branch from 0x%08x, AA=%u, LI=0x%03x, target/offset=0x%08x\r\n", oldpc, aa, li, target);

	if (aa)
		state->pc = target;
	else
		state->pc += target;
	state->pc &= ~0x3;

	if (lk)
		state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_LR)] = oldpc + 4;

	verbose("branched from 0x%08x -> 0x%08x\r\n", oldpc, state->pc);
	state->branched = true;
}

void _do_cond_branch(struct _ppcemu_state *state, uint bo, uint bi, uint lk, u32 target_addr) {
	bool ctr_ignore, cond_ignore, ctr_ok, cond_ok;
	u32 oldpc, *ctr, oldctr;

	ctr_ignore = !!(bo & 0x4);
	cond_ignore = !!(bo & 0x10);
	ctr_ok = true;
	cond_ok = true;

	ctr = &state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_CTR)];
	oldctr = *ctr;
	if (!ctr_ignore) {
		(*ctr)--;

		if (bo & 2)
			ctr_ok = *ctr == 0;
		else
			ctr_ok = *ctr != 0;
	}

	if (!cond_ignore)
		cond_ok = (cr_get_bit(state, (31 - bi)) == !!(bo & 0x8));
	branch_debug("_do_cond_branch: BO=0x%x, BI=0x%x, ctr_ignore=%d, cond_ignore=%d, ctr_ok=%d, cond_ok=%d, CR=0x%08x, oldCTR=0x%08x, CTR=0x%08x\r\n", bo, bi, ctr_ignore, cond_ignore, ctr_ok, cond_ok, state->cr, oldctr, *ctr);

	oldpc = state->pc;
	if (ctr_ok && cond_ok) {
		state->pc = target_addr;
		state->branched = true;
		if (lk)
			state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_LR)] = oldpc + 4;

		verbose("conditional branch from 0x%08x -> 0x%08x WAS taken\r\n", oldpc, target_addr);
	}
	else
		verbose("conditional branch from 0x%08x -> 0x%08x NOT taken\r\n", oldpc, target_addr);
}

void do_bc(struct _ppcemu_state *state, uint bo, uint bi, uint bd, uint aa, uint lk) {
	u32 ea;

	if (aa)
		ea = (u32)(i32)(i16)(bd << 2);
	else
		ea = state->pc + (i32)(i16)(bd << 2);

	_do_cond_branch(state, bo, bi, lk, ea);
}
