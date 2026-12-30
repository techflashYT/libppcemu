/*
 * libppcemu - PowerPC Instruction decoding
 *
 * Copyright (C) 2026 Techflash
 */

#define LOG_LEVEL decode_loglevel

#include <stdio.h>
#include <ppcemu/spr.h>
#include "decode.h"
#include "exception.h"
#include "instr.h"
#include "log.h"
#include "spr.h"
#include "state.h"
#include "types.h"

#ifdef DEBUG_INSTR_DECODE
#define decode_debug debug
#else
static void decode_debug(const char *fmt, ...) {
	(void)fmt;
}
#endif

static void do_illegal(struct _ppcemu_state *state, u32 inst) {
	warn("Illegal instruction: 0x%08x @ 0x%08x\r\n", inst, state->pc);
	exception_fire(state, EXCEPTION_PROGRAM);
}

/* bitwise wrappers */
static void _do_xor(struct _ppcemu_state *state, u32 inst) { do_xor(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_or(struct _ppcemu_state *state, u32 inst) { do_or(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_orc(struct _ppcemu_state *state, u32 inst) { do_orc(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_and(struct _ppcemu_state *state, u32 inst) { do_and(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_andc(struct _ppcemu_state *state, u32 inst) { do_andc(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_nand(struct _ppcemu_state *state, u32 inst) { do_nand(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_neg(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_neg(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_nor(struct _ppcemu_state *state, u32 inst) { do_nor(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_cntlzw(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_cntlzw(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_Rc(inst)); }
static void _do_slw(struct _ppcemu_state *state, u32 inst) { do_slw(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_sraw(struct _ppcemu_state *state, u32 inst) { do_sraw(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_srawi(struct _ppcemu_state *state, u32 inst) { do_srawi(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_SH(inst), INST_XO_Rc(inst)); }
static void _do_srw(struct _ppcemu_state *state, u32 inst) { do_srw(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_extsh(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_extsh(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_Rc(inst)); }
static void _do_extsb(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_extsb(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_Rc(inst)); }
static void _do_eqv(struct _ppcemu_state *state, u32 inst) { do_eqv(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }

/* special wrappers */
static void _do_mtspr(struct _ppcemu_state *state, u32 inst) { /* fucking IBM.... */
	u32 sprn = ((INST_XFX_I(inst) & 0x1f) << 5) | ((INST_XFX_I(inst) & 0x3e0) >> 5);
	NO_RC();
	do_mtspr(state, INST_XFX_rS(inst), sprn);
}
static void _do_mfspr(struct _ppcemu_state *state, u32 inst) {
	u32 sprn = ((INST_XFX_I(inst) & 0x1f) << 5) | ((INST_XFX_I(inst) & 0x3e0) >> 5);
	NO_RC();
	do_mfspr(state, INST_XFX_rD(inst), sprn);
}
static void _do_mftb(struct _ppcemu_state *state, u32 inst) {
	u32 tbrn = ((INST_XFX_I(inst) & 0x1f) << 5) | ((INST_XFX_I(inst) & 0x3e0) >> 5);
	NO_RC();
	if (tbrn != 268 && tbrn != 269) { /* enforce actually reading timebase */
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}
	do_mfspr(state, INST_XFX_rD(inst), tbrn);
}
static void _do_mtmsr(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_mtmsr(state, INST_XO_rS(inst)); }
static void _do_mfmsr(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_mfmsr(state, INST_XO_rD(inst)); }
static void _do_mtsr(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_mtsr(state, INST_XO_SR(inst), INST_XO_rS(inst)); }
static void _do_mtsrin(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mtsrin(state, INST_XO_rS(inst), INST_XO_rB(inst)); }
static void _do_mfsr(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_mfsr(state, INST_XO_SR(inst), INST_XO_rD(inst)); }
static void _do_mfsrin(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mfsrin(state, INST_XO_rD(inst), INST_XO_rB(inst)); }
static void _do_mfcr(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rA(inst) || INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mfcr(state, INST_XO_rD(inst)); }
static void _do_mcrf(struct _ppcemu_state *state, u32 inst) { if (inst & 0x63ffff) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mcrf(state, INST_XL_crfD(inst), INST_XL_crfS(inst)); }
static void _do_mtcrf(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XFX_I(inst) & 0x201) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mtcrf(state, INST_XFX_rS(inst), INST_XFX_CRM(inst)); }
static void _do_crand(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_crand(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_crandc(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_crandc(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_creqv(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_creqv(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_crnand(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_crnand(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_crnor(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_crnor(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_cror(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_cror(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_crorc(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_crorc(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_crxor(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_crxor(state, INST_XL_crbD(inst), INST_XL_crbA(inst), INST_XL_crbB(inst)); }
static void _do_tw(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_tw(state, INST_XO_TO(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }

/* branch wrappers */
static void _do_bclr(struct _ppcemu_state *state, u32 inst) { if (INST_XL_I(inst) & 0x1f) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_bclr(state, INST_XL_BO(inst), INST_XL_BI(inst), INST_XL_LK(inst)); }
static void _do_bcctr(struct _ppcemu_state *state, u32 inst) { if (INST_XL_I(inst) & 0x1f) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_bcctr(state, INST_XL_BO(inst), INST_XL_BI(inst), INST_XL_LK(inst)); }

/* arithmetic wrappers */
static void _do_subf(struct _ppcemu_state *state, u32 inst) { do_subf(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_subfc(struct _ppcemu_state *state, u32 inst) { do_subfc(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_subfe(struct _ppcemu_state *state, u32 inst) { do_subfe(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_subfze(struct _ppcemu_state *state, u32 inst) { do_subfze(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_subfme(struct _ppcemu_state *state, u32 inst) { do_subfme(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_add(struct _ppcemu_state *state, u32 inst) { do_add(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_addc(struct _ppcemu_state *state, u32 inst) { do_addc(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_adde(struct _ppcemu_state *state, u32 inst) { do_adde(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_addze(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_addze(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_addme(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_addme(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_divw(struct _ppcemu_state *state, u32 inst) { do_divw(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_divwu(struct _ppcemu_state *state, u32 inst) { do_divwu(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }
static void _do_mulhwu(struct _ppcemu_state *state, u32 inst) { do_mulhwu(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_mulhw(struct _ppcemu_state *state, u32 inst) { do_mulhw(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_Rc(inst)); }
static void _do_mullw(struct _ppcemu_state *state, u32 inst) { do_mullw(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), INST_XO_OE(inst), INST_XO_Rc(inst)); }

/* load/store wrappers */
static void _do_lwzx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load(state, 4, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_lhzx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load(state, 2, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_lbzx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load(state, 1, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_lwzux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_update(state, 4, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lhzux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_update(state, 2, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lbzux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_update(state, 1, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lhax(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_signext(state, 2, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lhaux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_signext_update(state, 2, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lwarx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_conditional(state, 4, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lwbrx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_brev(state, 4, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_lhbrx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_load_brev(state, 2, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_lswi(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_lswi(state, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_NB(inst)); }
static void _do_stwx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store(state, 4, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_sthx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store(state, 2, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_stbx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store(state, 1, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst), NULL); }
static void _do_stwux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store_update(state, 4, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_sthux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store_update(state, 2, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_stbux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store_update(state, 1, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_stwcx(struct _ppcemu_state *state, u32 inst) { REQ_RC(); do_indexed_store_conditional(state, 4, INST_XO_rD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_stwbrx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store_brev(state, 4, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_sthbrx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_indexed_store_brev(state, 2, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_stswi(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_stswi(state, INST_XO_rS(inst), INST_XO_rA(inst), INST_XO_NB(inst)); }

/* cache / sync wrappers */
static void _do_dcbf(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rS(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_dcbf(state, INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_dcbst(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rS(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_dcbst(state, INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_icbi(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rS(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_icbi(state, INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_dcbi(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rS(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_dcbi(state, INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_dcbz(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rS(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_dcbz(state, INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_eieio(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rD(inst) || INST_XO_rA(inst) || INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); }; do_eieio(state); }
static void _do_tlbie(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rD(inst) || INST_XO_rA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); }; do_tlbie(state, INST_XO_rB(inst)); }
static void _do_tlbsync(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rD(inst) || INST_XO_rA(inst) || INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); }; do_tlbsync(state); }
static void _do_dcbt(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rS(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_dcbt(state, INST_XO_rA(inst), INST_XO_rB(inst)); }
#define _do_dcbtst _do_dcbt /* they do the same thing */
static void _do_dcbz_l(struct _ppcemu_state *state, u32 inst) { NO_RC(); if (INST_XO_rS(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_dcbz_l(state, INST_XO_rA(inst), INST_XO_rB(inst)); }

/* comparison wrappers */
static void _do_cmpl(struct _ppcemu_state *state, u32 inst) {
	uint rD, crfD;
	NO_RC();
	rD = INST_XO_rD(inst);
	crfD = rD >> 2;
	if (rD & 3) { /* forced-zero bit or L bit */
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}
	do_cmpl(state, crfD, INST_XO_rA(inst), INST_XO_rB(inst));
}
static void _do_cmp(struct _ppcemu_state *state, u32 inst) {
	uint rD, crfD;
	NO_RC();
	rD = INST_XO_rD(inst);
	crfD = rD >> 2;
	if (rD & 3) { /* forced-zero bit or L bit */
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}
	do_cmp(state, crfD, INST_XO_rA(inst), INST_XO_rB(inst));
}

/* Paired Singles wrappers */
static void _do_ps_merge00(struct _ppcemu_state *state, u32 inst) { do_ps_merge00(state, INST_XO_frD(inst), INST_XO_frA(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_ps_merge01(struct _ppcemu_state *state, u32 inst) { do_ps_merge01(state, INST_XO_frD(inst), INST_XO_frA(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_ps_merge10(struct _ppcemu_state *state, u32 inst) { do_ps_merge10(state, INST_XO_frD(inst), INST_XO_frA(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_ps_merge11(struct _ppcemu_state *state, u32 inst) { do_ps_merge11(state, INST_XO_frD(inst), INST_XO_frA(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_psq_lx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_psq_lx(state, INST_PSX_frD(inst), INST_PSX_rA(inst), INST_PSX_rB(inst), INST_PSX_W(inst), INST_PSX_PSQ(inst)); }
static void _do_psq_lux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_psq_lux(state, INST_PSX_frD(inst), INST_PSX_rA(inst), INST_PSX_rB(inst), INST_PSX_W(inst), INST_PSX_PSQ(inst)); }
static void _do_psq_stx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_psq_stx(state, INST_PSX_frS(inst), INST_PSX_rA(inst), INST_PSX_rB(inst), INST_PSX_W(inst), INST_PSX_PSQ(inst)); }
static void _do_psq_stux(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_psq_stux(state, INST_PSX_frS(inst), INST_PSX_rA(inst), INST_PSX_rB(inst), INST_PSX_W(inst), INST_PSX_PSQ(inst)); }
static void _do_ps_mr(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_mr(state, INST_XO_frD(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_ps_sum0(struct _ppcemu_state *state, u32 inst) { do_ps_sum0(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_sum1(struct _ppcemu_state *state, u32 inst) { do_ps_sum1(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_muls0(struct _ppcemu_state *state, u32 inst) { if (INST_A_frB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_muls0(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_muls1(struct _ppcemu_state *state, u32 inst) { if (INST_A_frB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_muls1(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_madds0(struct _ppcemu_state *state, u32 inst) { do_ps_madds0(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_madds1(struct _ppcemu_state *state, u32 inst) { do_ps_madds1(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_mul(struct _ppcemu_state *state, u32 inst) { if (INST_A_frB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_mul(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_madd(struct _ppcemu_state *state, u32 inst) { do_ps_madd(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_msub(struct _ppcemu_state *state, u32 inst) { do_ps_msub(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_neg(struct _ppcemu_state *state, u32 inst) { if (INST_XO_frA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_neg(state, INST_XO_frD(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_ps_sub(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_sub(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_ps_cmpo0(struct _ppcemu_state *state, u32 inst) { if (INST_A_frD(inst) & 3) { exception_fire(state, EXCEPTION_PROGRAM); return; }; NO_RC(); do_ps_cmpo0(state, INST_A_crfD(inst), INST_A_frA(inst), INST_A_frB(inst)); }
static void _do_ps_add(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_add(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_ps_nmsub(struct _ppcemu_state *state, u32 inst) { do_ps_nmsub(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_nmadd(struct _ppcemu_state *state, u32 inst) { do_ps_nmadd(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_ps_rsqrte(struct _ppcemu_state *state, u32 inst) { if (INST_A_frA(inst) || INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_rsqrte(state, INST_A_frD(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_ps_res(struct _ppcemu_state *state, u32 inst) { if (INST_A_frA(inst) || INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_ps_res(state, INST_A_frD(inst), INST_A_frB(inst), INST_A_Rc(inst)); }

/* Floating Point wrappers */
static void _do_fmr(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fmr(state, INST_XO_frD(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_mtfsf(struct _ppcemu_state *state, u32 inst) { if (INST_XFL_I(inst) & 0x201) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mtfsf(state, INST_XFL_FM(inst), INST_XFL_frB(inst), INST_XFL_Rc(inst)); }
static void _do_mtfsfi(struct _ppcemu_state *state, u32 inst) { if (inst & 0x007f0800) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mtfsfi(state, INST_A_crfD(inst), INST_MTFSFI_IMM(inst), INST_A_Rc(inst)); }
static void _do_mtfsb0(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rA(inst) || INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mtfsb0(state, INST_XO_crbD(inst), INST_XO_Rc(inst)); }
static void _do_mtfsb1(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rA(inst) || INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_mtfsb1(state, INST_XO_crbD(inst), INST_XO_Rc(inst)); }
static void _do_stfiwx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_stfiwx(state, INST_XO_frS(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_stfsux(struct _ppcemu_state *state, u32 inst) { u32 rA = INST_XO_rA(inst); NO_RC(); state->gpr[rA] = do_stfsx(state, INST_XO_frS(inst), rA, INST_XO_rB(inst)); }
static void _do_stfdux(struct _ppcemu_state *state, u32 inst) { u32 rA = INST_XO_rA(inst); NO_RC(); state->gpr[rA] = do_stfdx(state, INST_XO_frS(inst), rA, INST_XO_rB(inst)); }
static void _do_stfsx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_stfsx(state, INST_XO_frS(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_stfdx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_stfdx(state, INST_XO_frS(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_fctiwz(struct _ppcemu_state *state, u32 inst) { if (INST_XO_frA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fctiwz(state, INST_XO_frS(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_frsp(struct _ppcemu_state *state, u32 inst) { if (INST_XO_frA(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_frsp(state, INST_XO_frS(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_fmul(struct _ppcemu_state *state, u32 inst) { if (INST_A_frB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fmul(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fmuls(struct _ppcemu_state *state, u32 inst) { if (INST_A_frB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fmuls(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fadd(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fadd(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_fadds(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fadds(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_fmadd(struct _ppcemu_state *state, u32 inst) { do_fmadd(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fmadds(struct _ppcemu_state *state, u32 inst) { do_fmadds(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fmsub(struct _ppcemu_state *state, u32 inst) { do_fmsub(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fmsubs(struct _ppcemu_state *state, u32 inst) { do_fmsubs(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fnmsub(struct _ppcemu_state *state, u32 inst) { do_fnmsub(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fnmsubs(struct _ppcemu_state *state, u32 inst) { do_fnmsubs(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fnmadd(struct _ppcemu_state *state, u32 inst) { do_fnmadd(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fnmadds(struct _ppcemu_state *state, u32 inst) { do_fnmadds(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fdiv(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fdiv(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_fdivs(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fdivs(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_fsub(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fsub(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_fsubs(struct _ppcemu_state *state, u32 inst) { if (INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fsubs(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_fcmpu(struct _ppcemu_state *state, u32 inst) { if (inst & 0x00600001) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fcmpu(state, INST_XL_crfD(inst), INST_XO_frA(inst), INST_XO_frB(inst)); }
static void _do_fcmpo(struct _ppcemu_state *state, u32 inst) { if (inst & 0x00600001) { exception_fire(state, EXCEPTION_PROGRAM); return; }; do_fcmpo(state, INST_XL_crfD(inst), INST_XO_frA(inst), INST_XO_frB(inst)); }
static void _do_lfdx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_lfdx(state, INST_XO_frD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lfsx(struct _ppcemu_state *state, u32 inst) { NO_RC(); do_lfsx(state, INST_XO_frD(inst), INST_XO_rA(inst), INST_XO_rB(inst)); }
static void _do_lfdux(struct _ppcemu_state *state, u32 inst) { uint rA = INST_XO_rA(inst); NO_RC(); state->gpr[rA] = do_lfdx(state, INST_XO_frD(inst), rA, INST_XO_rB(inst)); }
static void _do_lfsux(struct _ppcemu_state *state, u32 inst) { uint rA = INST_XO_rA(inst); NO_RC(); state->gpr[rA] = do_lfsx(state, INST_XO_frD(inst), rA, INST_XO_rB(inst)); }
static void _do_fneg(struct _ppcemu_state *state, u32 inst) { do_fneg(state, INST_XO_frD(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_fabs(struct _ppcemu_state *state, u32 inst) { do_fabs(state, INST_XO_frD(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_frsqrte(struct _ppcemu_state *state, u32 inst) { do_frsqrte(state, INST_XO_frD(inst), INST_XO_frB(inst), INST_XO_Rc(inst)); }
static void _do_fsel(struct _ppcemu_state *state, u32 inst) { do_fsel(state, INST_A_frD(inst), INST_A_frA(inst), INST_A_frB(inst), INST_A_frC(inst), INST_A_Rc(inst)); }
static void _do_fres(struct _ppcemu_state *state, u32 inst) { if (INST_A_frA(inst) || INST_A_frC(inst)) { exception_fire(state, EXCEPTION_PROGRAM); }; do_fres(state, INST_A_frD(inst), INST_A_frB(inst), INST_A_Rc(inst)); }
static void _do_mffs(struct _ppcemu_state *state, u32 inst) { if (INST_XO_rA(inst) || INST_XO_rB(inst)) { exception_fire(state, EXCEPTION_PROGRAM); }; do_mffs(state, INST_XO_frD(inst), INST_XO_Rc(inst)); }

/* primary opcode wrappers */
static void _do_twi(struct _ppcemu_state *state, u32 inst) { do_twi(state, INST_D_TO(inst), INST_D_rA(inst), INST_D_SIMM(inst)); }
static void _do_mulli(struct _ppcemu_state *state, u32 inst) { do_mulli(state, INST_D_rD(inst), INST_D_rA(inst), INST_D_SIMM(inst)); }
static void _do_subfic(struct _ppcemu_state *state, u32 inst) { do_subfic(state, INST_D_rD(inst), INST_D_rA(inst), INST_D_SIMM(inst)); }
static void _do_cmpli(struct _ppcemu_state *state, u32 inst) { uint rD = INST_D_rD(inst); if (rD & 3) { /* forced-zero bit or L bit */ exception_fire(state, EXCEPTION_PROGRAM); return; }; do_cmpli(state, rD >> 2, INST_D_rA(inst), INST_D_UIMM(inst)); }
static void _do_cmpi(struct _ppcemu_state *state, u32 inst) { uint rD = INST_D_rD(inst); if (rD & 3) { /* forced-zero bit or L bit */ exception_fire(state, EXCEPTION_PROGRAM); return; }; do_cmpi(state, rD >> 2, INST_D_rA(inst), INST_D_SIMM(inst)); }
static void _do_addic(struct _ppcemu_state *state, u32 inst) { do_addic(state, INST_D_rD(inst), INST_D_rA(inst), INST_D_SIMM(inst), 0); }
static void _do_addic_rc(struct _ppcemu_state *state, u32 inst) { do_addic(state, INST_D_rD(inst), INST_D_rA(inst), INST_D_SIMM(inst), 1); }
static void _do_addi(struct _ppcemu_state *state, u32 inst) { do_addi(state, INST_D_rD(inst), INST_D_rA(inst), INST_D_SIMM(inst)); }
static void _do_addis(struct _ppcemu_state *state, u32 inst) { do_addis(state, INST_D_rD(inst), INST_D_rA(inst), INST_D_SIMM(inst)); }
static void _do_bc(struct _ppcemu_state *state, u32 inst) { do_bc(state, INST_D_BO(inst), INST_D_BI(inst), INST_D_BD(inst), INST_D_AA(inst), INST_D_LK(inst)); }
static void _do_sc(struct _ppcemu_state *state, u32 inst) {
	u32 oldpc;
	if (inst & 0x3fffffd || !(inst & 0x2))
		exception_fire(state, EXCEPTION_PROGRAM);
	else {
		oldpc = state->pc;
		exception_fire(state, EXCEPTION_SYSCALL);
		state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_SRR0)] = oldpc + 4;
	}
}
static void _do_branch(struct _ppcemu_state *state, u32 inst) { do_branch(state, INST_I_LI(inst), INST_I_AA(inst), INST_I_LK(inst)); }
static void _do_rlwimi(struct _ppcemu_state *state, u32 inst) { do_rlwimi(state, INST_M_rS(inst), INST_M_rA(inst), INST_M_SH(inst), INST_M_MB(inst), INST_M_ME(inst), INST_M_Rc(inst)); }
static void _do_rlwinm(struct _ppcemu_state *state, u32 inst) { do_rlwinm(state, INST_M_rS(inst), INST_M_rA(inst), INST_M_SH(inst), INST_M_MB(inst), INST_M_ME(inst), INST_M_Rc(inst)); }
static void _do_rlwnm(struct _ppcemu_state *state, u32 inst) { do_rlwnm(state, INST_M_rS(inst), INST_M_rA(inst), INST_M_rB(inst), INST_M_MB(inst), INST_M_ME(inst), INST_M_Rc(inst)); }
static void _do_ori(struct _ppcemu_state *state, u32 inst) { do_ori(state, INST_D_rS(inst), INST_D_rA(inst), INST_D_UIMM(inst)); }
static void _do_oris(struct _ppcemu_state *state, u32 inst) { do_oris(state, INST_D_rS(inst), INST_D_rA(inst), INST_D_UIMM(inst)); }
static void _do_xori(struct _ppcemu_state *state, u32 inst) { do_xori(state, INST_D_rS(inst), INST_D_rA(inst), INST_D_UIMM(inst)); }
static void _do_xoris(struct _ppcemu_state *state, u32 inst) { do_xori(state, INST_D_rS(inst), INST_D_rA(inst), INST_D_UIMM(inst) << 16); }
static void _do_andi(struct _ppcemu_state *state, u32 inst) { do_andi(state, INST_D_rS(inst), INST_D_rA(inst), INST_D_UIMM(inst)); }
static void _do_andis(struct _ppcemu_state *state, u32 inst) { do_andis(state, INST_D_rS(inst), INST_D_rA(inst), INST_D_UIMM(inst)); }
static void _do_lwz(struct _ppcemu_state *state, u32 inst) { do_basic_load(state, 4, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst), NULL); }
static void _do_lwzu(struct _ppcemu_state *state, u32 inst) { do_basic_load_update(state, 4, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lbz(struct _ppcemu_state *state, u32 inst) { do_basic_load(state, 1, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst), NULL); }
static void _do_lbzu(struct _ppcemu_state *state, u32 inst) { do_basic_load_update(state, 1, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_stw(struct _ppcemu_state *state, u32 inst) { do_basic_store(state, 4, INST_D_rS(inst), INST_D_rA(inst), INST_D_D(inst), NULL); }
static void _do_stwu(struct _ppcemu_state *state, u32 inst) { do_basic_store_update(state, 4, INST_D_rS(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_stb(struct _ppcemu_state *state, u32 inst) { do_basic_store(state, 1, INST_D_rS(inst), INST_D_rA(inst), INST_D_D(inst), NULL); }
static void _do_stbu(struct _ppcemu_state *state, u32 inst) { do_basic_store_update(state, 1, INST_D_rS(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lhz(struct _ppcemu_state *state, u32 inst) { do_basic_load(state, 2, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst), NULL); }
static void _do_lhzu(struct _ppcemu_state *state, u32 inst) { do_basic_load_update(state, 2, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lha(struct _ppcemu_state *state, u32 inst) { do_basic_load_signext(state, 2, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lhau(struct _ppcemu_state *state, u32 inst) { do_basic_load_signext_update(state, 2, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_sth(struct _ppcemu_state *state, u32 inst) { do_basic_store(state, 2, INST_D_rS(inst), INST_D_rA(inst), INST_D_D(inst), NULL); }
static void _do_sthu(struct _ppcemu_state *state, u32 inst) { do_basic_store_update(state, 2, INST_D_rS(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lmw(struct _ppcemu_state *state, u32 inst) { do_lmw(state, INST_D_rD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_stmw(struct _ppcemu_state *state, u32 inst) { do_stmw(state, INST_D_rS(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lfs(struct _ppcemu_state *state, u32 inst) { do_lfs(state, INST_D_frD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lfsu(struct _ppcemu_state *state, u32 inst) { uint rA = INST_D_rA(inst); state->gpr[rA] = do_lfs(state, INST_D_frD(inst), rA, INST_D_D(inst)); }
static void _do_lfd(struct _ppcemu_state *state, u32 inst) { do_lfd(state, INST_D_frD(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_lfdu(struct _ppcemu_state *state, u32 inst) { uint rA = INST_D_rA(inst); state->gpr[rA] = do_lfd(state, INST_D_frD(inst), rA, INST_D_D(inst)); }
static void _do_stfs(struct _ppcemu_state *state, u32 inst) { do_stfs(state, INST_D_frS(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_stfsu(struct _ppcemu_state *state, u32 inst) { uint rA = INST_D_rA(inst); if (!rA) { exception_fire(state, EXCEPTION_PROGRAM); return; }; state->gpr[rA] = do_stfs(state, INST_D_frS(inst), rA, INST_D_D(inst)); }
static void _do_stfd(struct _ppcemu_state *state, u32 inst) { do_stfd(state, INST_D_frS(inst), INST_D_rA(inst), INST_D_D(inst)); }
static void _do_stfdu(struct _ppcemu_state *state, u32 inst) { uint rA = INST_D_rA(inst); if (!rA) { exception_fire(state, EXCEPTION_PROGRAM); return; }; state->gpr[rA] = do_stfd(state, INST_D_frS(inst), rA, INST_D_D(inst)); }
static void _do_psq_l(struct _ppcemu_state *state, u32 inst) { do_psq_l(state, INST_PS_frD(inst), INST_PS_rA(inst), INST_PS_W(inst), INST_PS_PSQ(inst), INST_PS_D(inst), false); }
static void _do_psq_lu(struct _ppcemu_state *state, u32 inst) { do_psq_l(state, INST_PS_frD(inst), INST_PS_rA(inst), INST_PS_W(inst), INST_PS_PSQ(inst), INST_PS_D(inst), true); }
static void _do_psq_st(struct _ppcemu_state *state, u32 inst) { do_psq_st(state, INST_PS_frS(inst), INST_PS_rA(inst), INST_PS_W(inst), INST_PS_PSQ(inst), INST_PS_D(inst), false); }
static void _do_psq_stu(struct _ppcemu_state *state, u32 inst) { do_psq_st(state, INST_PS_frS(inst), INST_PS_rA(inst), INST_PS_W(inst), INST_PS_PSQ(inst), INST_PS_D(inst), true); }

static void (*opc63_handlers[1024])(struct _ppcemu_state *state, u32 inst) = {
	/* 0  */   _do_fcmpu,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_frsp,   do_illegal, do_illegal, _do_fctiwz,
	/* 16 */   do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 32 */   _do_fcmpo,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_mtfsb1, do_illegal, _do_fneg,   do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 48 */   do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 64 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_mtfsb0, do_illegal, _do_fmr,    do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 80 */   do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 96 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 112 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 128 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_mtfsfi, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 144 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 160 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 176 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 192 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 208 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 224 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 240 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 256 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_fabs,   do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 272 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 288 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 304 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 320 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 336 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 352 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 368 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 384 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 400 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 416 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 432 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 448 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 464 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 480 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 496 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 512 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 528 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 544 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 560 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 576 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_mffs,   do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 592 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 608 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 624 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 640 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 656 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 672 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 688 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 704 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_mtfsf,  do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 720 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 736 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 752 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 768 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 784 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 800 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 816 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 832 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 848 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 864 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 880 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 896 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 912 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 928 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 944 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 960 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 976 */  do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
	/* 992 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 1008 */ do_illegal, do_illegal, _do_fdiv,   do_illegal, _do_fsub,   _do_fadd,   do_illegal, _do_fsel,   do_illegal, _do_fmul,   _do_frsqrte, do_illegal, _do_fmsub,  _do_fmadd,  _do_fnmsub, _do_fnmadd,
};

static void (*opc59_handlers[32])(struct _ppcemu_state *state, u32 inst) = {
	/* 0  */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal,
	/* 16 */   do_illegal, do_illegal, _do_fdivs,  do_illegal, _do_fsubs,  _do_fadds,  do_illegal, do_illegal, _do_fres,   _do_fmuls,  do_illegal, do_illegal, _do_fmsubs, _do_fmadds, _do_fnmsubs, _do_fnmadds,
};

static void (*opc31_handlers[1024])(struct _ppcemu_state *state, u32 inst) = {
	/* 0  */   _do_cmp,    do_illegal, do_illegal, do_illegal, _do_tw,     do_illegal, do_illegal,  do_illegal, _do_subfc,  do_illegal, _do_addc,   _do_mulhwu, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 16 */   do_illegal, do_illegal, do_illegal, _do_mfcr,   _do_lwarx,  do_illegal, do_illegal,  _do_lwzx,   _do_slw,    do_illegal, _do_cntlzw, do_illegal, _do_and,    do_illegal, do_illegal, do_illegal,
	/* 32 */   _do_cmpl,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subf,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 48 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_dcbst,   _do_lwzux , do_illegal, do_illegal, do_illegal, do_illegal, _do_andc,   do_illegal, do_illegal, do_illegal,
	/* 64 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, _do_mulhw,  do_illegal, do_illegal, do_illegal, do_illegal,
	/* 80 */   do_illegal, do_illegal, do_illegal, _do_mfmsr,  do_illegal, do_illegal, _do_dcbf,    _do_lbzx,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 96 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_neg,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 112 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  _do_lbzux,  do_illegal, do_illegal, do_illegal, do_illegal, _do_nor,    do_illegal, do_illegal, do_illegal,
	/* 128 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subfe,  do_illegal, _do_adde,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 144 */  _do_mtcrf,  do_illegal, _do_mtmsr,  do_illegal, do_illegal, do_illegal, _do_stwcx,   _do_stwx,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 160 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 176 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  _do_stwux,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 192 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subfze, do_illegal, _do_addze,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 208 */  do_illegal, do_illegal, _do_mtsr,   do_illegal, do_illegal, do_illegal, do_illegal,  _do_stbx,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 224 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subfme, do_illegal, _do_addme,  _do_mullw,  do_illegal, do_illegal, do_illegal, do_illegal,
	/* 240 */  do_illegal, do_illegal, _do_mtsrin, do_illegal, do_illegal, do_illegal, _do_dcbtst,  _do_stbux,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 256 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, _do_add,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 272 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_dcbt,    _do_lhzx,   do_illegal, do_illegal, do_illegal, do_illegal, _do_eqv,    do_illegal, do_illegal, do_illegal,
	/* 288 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 304 */  do_illegal, do_illegal, _do_tlbie,  do_illegal, do_illegal, do_illegal, do_illegal,  _do_lhzux,  do_illegal, do_illegal, do_illegal, do_illegal, _do_xor,    do_illegal, do_illegal, do_illegal,
	/* 320 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 336 */  do_illegal, do_illegal, do_illegal, _do_mfspr,  do_illegal, do_illegal, do_illegal,  _do_lhax,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 352 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 368 */  do_illegal, do_illegal, do_illegal, _do_mftb,   do_illegal, do_illegal, do_illegal,  _do_lhaux,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 384 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 400 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  _do_sthx,   do_illegal, do_illegal, do_illegal, do_illegal, _do_orc,    do_illegal, do_illegal, do_illegal,
	/* 416 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 432 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  _do_sthux,  do_illegal, do_illegal, do_illegal, do_illegal, _do_or,     do_illegal, do_illegal, do_illegal,
	/* 448 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, _do_divwu,  do_illegal, do_illegal, do_illegal, do_illegal,
	/* 464 */  do_illegal, do_illegal, do_illegal, _do_mtspr,  do_illegal, do_illegal, _do_dcbi,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_nand,   do_illegal, do_illegal, do_illegal,
	/* 480 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, _do_divw,   do_illegal, do_illegal, do_illegal, do_illegal,
	/* 496 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 512 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subfc,  do_illegal, _do_addc,   _do_mulhwu, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 528 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_lwbrx,   _do_lfsx,   _do_srw,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 544 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subf,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 560 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_tlbsync, _do_lfsux,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 576 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 592 */  do_illegal, do_illegal, do_illegal, _do_mfsr,   do_illegal, _do_lswi,   do_sync,     _do_lfdx,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 608 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_neg,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 624 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  _do_lfdux,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 640 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subfe,  do_illegal, _do_adde,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 656 */  do_illegal, do_illegal, do_illegal, _do_mfsrin, do_illegal, do_illegal, _do_stwbrx,  _do_stfsx,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 672 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 688 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  _do_stfsux, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 704 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subfze, do_illegal, _do_addze,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 720 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_stswi,  do_illegal,  _do_stfdx,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 736 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_subfme, do_illegal, _do_addme,  _do_mullw,  do_illegal, do_illegal, do_illegal, do_illegal,
	/* 752 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  _do_stfdux, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 768 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, _do_add,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 784 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_lhbrx,   do_illegal, _do_sraw,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 800 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 816 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, _do_srawi,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 832 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 848 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_eieio,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 864 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 880 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 896 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 912 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_sthbrx,  do_illegal, do_illegal, do_illegal, _do_extsh,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 928 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 944 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, _do_extsb,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 960 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, _do_divwu,  do_illegal, do_illegal, do_illegal, do_illegal,
	/* 976 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_icbi,    _do_stfiwx, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 992 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,  do_illegal, do_illegal, do_illegal, do_illegal, _do_divw,   do_illegal, do_illegal, do_illegal, do_illegal,
	/* 1008 */ do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_dcbz,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
};

static void (*opc19_handlers[1024])(struct _ppcemu_state *state, u32 inst) = {
	/* 0  */   _do_mcrf,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 16 */   _do_bclr,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 32 */   do_illegal, _do_crnor,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 48 */   do_illegal, do_illegal, do_rfi,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 64 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 80 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 96 */   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 112 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 128 */  do_illegal, _do_crandc, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 144 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_isync,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 160 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 176 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 192 */  do_illegal, _do_crxor,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 208 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 224 */  do_illegal, _do_crnand, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 240 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 256 */  do_illegal, _do_crand,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 272 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 288 */  do_illegal, _do_creqv,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 304 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 320 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 336 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 352 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 368 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 384 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 400 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 416 */  do_illegal, _do_crorc,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 432 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 448 */  do_illegal, _do_cror,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 464 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 480 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 496 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 512 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 528 */  _do_bcctr,  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 544 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 560 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 576 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 592 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_sync,    do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 608 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 624 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 640 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 656 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 672 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 688 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 704 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 720 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 736 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 752 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 768 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 784 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 800 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 816 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 832 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 848 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 864 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 880 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 896 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 912 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 928 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 944 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 960 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 976 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 992 */  do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
	/* 1008 */ do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, do_illegal,
};

static void (*opc4_handlers[1024])(struct _ppcemu_state *state, u32 inst) = {
	/* 0  */   do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 16 */   do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 32 */   _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 48 */   do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 64 */   do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, _do_ps_mr,  do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 80 */   do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 96 */   _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 112 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 128 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 144 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 160 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 176 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 192 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 208 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 224 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 240 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 256 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 272 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 288 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 304 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 320 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 336 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 352 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 368 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 384 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 400 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 416 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 432 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 448 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 464 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 480 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 496 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 512 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 528 */  _do_ps_merge00, do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 544 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 560 */  _do_ps_merge01, do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 576 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 592 */  _do_ps_merge10, do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 608 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 624 */  _do_ps_merge11, do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 640 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 656 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 672 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 688 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 704 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 720 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 736 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 752 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 768 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 784 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 800 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 816 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 832 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 848 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 864 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 880 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 896 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 912 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 928 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 944 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 960 */  do_illegal,     do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lx, _do_psq_stx, do_illegal, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 976 */  do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, do_illegal, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
	/* 992 */  _do_ps_cmpo0,   do_illegal, do_illegal, do_illegal, do_illegal, do_illegal, _do_psq_lux, _do_psq_stux, _do_ps_neg, do_illegal, _do_ps_sum0,   _do_ps_sum1, _do_ps_muls0, _do_ps_muls1, _do_ps_madds0, _do_ps_madds1,
	/* 1008 */ do_illegal,     do_illegal, do_illegal, do_illegal, _do_ps_sub, _do_ps_add, _do_dcbz_l, do_illegal, _do_ps_res, _do_ps_mul, _do_ps_rsqrte, do_illegal,  _do_ps_msub,  _do_ps_madd,  _do_ps_nmsub,  _do_ps_nmadd,
}  ;


ppcemu_insn_handler ppcemu_decode(u32 inst) {
	decode_debug("decoding 0x%08x, top-level opcode: %d\r\n", inst, INST_OPCD(inst));
	switch (INST_OPCD(inst)) {
	case 3: return _do_twi; /* twi */
	case 4: return opc4_handlers[INST_XL_XO(inst)]; /* X form instruction */
	case 7: return _do_mulli; /* mulli */
	case 8: return _do_subfic; /* subfic */
	case 10: return _do_cmpli; /* cmpli */
	case 11: return _do_cmpi; /* cmpi */
	case 12: return _do_addic; /* addic */
	case 13: return _do_addic_rc; /* addic. */
	case 14: return _do_addi; /* addi */
	case 15: return _do_addis; /* addis */
	case 16: return _do_bc; /* bc */
	case 17: return _do_sc; /* sc */
	case 18: return _do_branch; /* branch */
	case 19: return opc19_handlers[INST_XL_XO(inst)]; /* X form instructions */
	case 20: return _do_rlwimi; /* rlwimi */
	case 21: return _do_rlwinm; /* rlwinm */
	case 23: return _do_rlwnm; /* rlwnm */
	case 24: return _do_ori; /* ori */
	case 25: return _do_oris; /* oris */
	case 26: return _do_xori; /* xori */
	case 27: return _do_xoris; /* xoris */
	case 28: return _do_andi; /* andi. */
	case 29: return _do_andis; /* andis. */
	case 31: return opc31_handlers[INST_XFX_XO(inst)]; /* X form instructions */
	case 32: return _do_lwz; /* lwz */
	case 33: return _do_lwzu; /* lwzu */
	case 34: return _do_lbz; /* lbz */
	case 35: return _do_lbzu; /* lbzu */
	case 36: return _do_stw; /* stw */
	case 37: return _do_stwu; /* stwu */
	case 38: return _do_stb; /* stb */
	case 39: return _do_stbu; /* stbu */
	case 40: return _do_lhz; /* lhz */
	case 41: return _do_lhzu; /* lhzu */
	case 42: return _do_lha; /* lha */
	case 43: return _do_lhau; /* lhau */
	case 44: return _do_sth; /* sth */
	case 45: return _do_sthu; /* sthu */
	case 46: return _do_lmw; /* lmw */
	case 47: return _do_stmw; /* stmw */
	case 48: return _do_lfs; /* lfs */
	case 49: return _do_lfsu; /* lfsu */
	case 50: return _do_lfd; /* lfd */
	case 51: return _do_lfdu; /* lfdu */
	case 52: return _do_stfs; /* stfs */
	case 53: return _do_stfsu; /* stfsu */
	case 54: return _do_stfd; /* stfd */
	case 55: return _do_stfdu; /* stfdu */
	case 56: return _do_psq_l; /* psq_l */
	case 57: return _do_psq_lu; /* psq_lu */
	case 59: return opc59_handlers[INST_A_XO(inst)]; /* A form instructions */
	case 60: return _do_psq_st; /* psq_st */
	case 61: return _do_psq_stu; /* psq_stu */
	case 63: return opc63_handlers[INST_XL_XO(inst)]; /* A and X form instructions */
	default: return do_illegal;
	}
}

void ppcemu_decode_cached(struct _ppcemu_state *state, u32 inst) {
	struct decoded_insn *insn = &state->ifetch_block[(state->pc & CACHE_LINE_MASK) >> 2];

	insn->handler = ppcemu_decode(inst);
	insn->handler(state, inst);
}

void _ppcemu_exec(struct _ppcemu_state *state, ppcemu_insn_handler handler, u32 inst) {
	state->branched = false;

	verbose("executing: 0x%08x\r\n", inst);
	handler(state, inst);

	if (!state->branched)
		state->pc += 4;
}
