/*
 * libppcemu - Internal Headers - Instructions
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_INTERNAL_INSTR_H
#define _LIBPPCEMU_INTERNAL_INSTR_H

#include "cr.h"
#include "mem.h"
#include "state.h"
#include "types.h"

/* arithmetic */
extern void generic_addi(struct _ppcemu_state *state, uint rD, uint rA, i32 simm);
#define do_addi(s, rD, rA, simm) generic_addi(s, rD, rA, (i32)(i16)simm)
#define do_addis(s, rD, rA, simm) generic_addi(s, rD, rA, (i32)((u32)(u16)(simm) << 16))
extern void do_add(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint OE, uint Rc);
extern void do_addc(struct _ppcemu_state *state, uint rD, uint rA, u16 rB, uint OE, uint Rc);
extern void do_adde(struct _ppcemu_state *state, uint rD, uint rA, u16 rB, uint OE, uint Rc);
extern void do_addze(struct _ppcemu_state *state, uint rD, uint rA, uint OE, uint Rc);
extern void do_addme(struct _ppcemu_state *state, uint rD, uint rA, uint OE, uint Rc);
extern void do_addic(struct _ppcemu_state *state, uint rD, uint rA, u16 simm, uint Rc);
extern void do_subf(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint OE, uint Rc);
extern void do_neg(struct _ppcemu_state *state, uint rD, uint rA, uint OE, uint Rc);
extern void do_subfic(struct _ppcemu_state *state, uint rD, uint rA, u16 simm);
extern void do_subfc(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint OE, uint Rc);
extern void do_subfe(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint OE, uint Rc);
extern void do_subfze(struct _ppcemu_state *state, uint rD, uint rA, uint OE, uint Rc);
extern void do_subfme(struct _ppcemu_state *state, uint rD, uint rA, uint OE, uint Rc);
extern void do_divw(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint OE, uint Rc);
extern void do_divwu(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint OE, uint Rc);
extern void do_mulhw(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint Rc);
extern void do_mulhwu(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint Rc);
extern void do_mullw(struct _ppcemu_state *state, uint rD, uint rA, uint rB, uint OE, uint Rc);
extern void do_mulli(struct _ppcemu_state *state, uint rD, uint rA, u16 simm);

/* bitwise operations */
extern void xori_common(struct _ppcemu_state *state, uint rS, uint rA, u32 uimm);
#define do_xori(s, rS, rA, uimm) xori_common(s, rS, rA, uimm)
#define do_xoris(s, rS, rA, uimm) xori_common(s, rS, rA, (uimm << 16))
extern void do_xor(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void ori_common(struct _ppcemu_state *state, uint rS, uint rA, u32 uimm);
#define do_ori(s, rS, rA, uimm) ori_common(s, rS, rA, uimm)
#define do_oris(s, rS, rA, uimm) ori_common(s, rS, rA, (uimm << 16))
extern void do_or(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_orc(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void andi_common(struct _ppcemu_state *state, uint rS, uint rA, u32 uimm);
#define do_andi(s, rS, rA, uimm) andi_common(s, rS, rA, uimm)
#define do_andis(s, rS, rA, uimm) andi_common(s, rS, rA, (uimm << 16))
extern void do_and(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_andc(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_rlwimi(struct _ppcemu_state *state, uint rS, uint rA, uint SH, uint MB, uint ME, uint Rc);
extern void do_rlwinm(struct _ppcemu_state *state, uint rS, uint rA, uint SH, uint MB, uint ME, uint Rc);
extern void do_rlwnm(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint MB, uint ME, uint Rc);
extern void do_nand(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_neg(struct _ppcemu_state *state, uint rD, uint rA, uint OE, uint Rc);
extern void do_nor(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_cntlzw(struct _ppcemu_state *state, uint rS, uint rA, uint Rc);
extern void do_slw(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_sraw(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_srawi(struct _ppcemu_state *state, uint rS, uint rA, uint SH, uint Rc);
extern void do_srw(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);
extern void do_extsh(struct _ppcemu_state *state, uint rS, uint rA, uint Rc);
extern void do_extsb(struct _ppcemu_state *state, uint rS, uint rA, uint Rc);
extern void do_eqv(struct _ppcemu_state *state, uint rS, uint rA, uint rB, uint Rc);

/* branches */
extern void do_rfi(struct _ppcemu_state *state, u32 inst);
extern void do_branch(struct _ppcemu_state *state, u32 li, uint aa, uint lk);
extern void _do_cond_branch(struct _ppcemu_state *state, uint bo, uint bi, uint lk, u32 target_addr);
#define do_bclr(s, bo, bi, lk) _do_cond_branch(s, bo, bi, lk, s->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_LR)] & ~3)
#define do_bcctr(s, bo, bi, lk) _do_cond_branch(s, bo, bi, lk, s->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_CTR)] & ~3)
extern void do_bc(struct _ppcemu_state *state, uint bo, uint bi, uint bd, uint aa, uint lk);

/* cache / syncronization */
extern void do_isync(struct _ppcemu_state *state, u32 inst);
extern void do_sync(struct _ppcemu_state *state, u32 inst);
extern void do_sync(struct _ppcemu_state *state, u32 inst);
extern void do_eieio(struct _ppcemu_state *state);
extern void do_tlbie(struct _ppcemu_state *state, uint rB);
extern void do_tlbsync(struct _ppcemu_state *state);
extern void do_dcbf(struct _ppcemu_state *state, uint rA, uint rB);
extern void do_dcbst(struct _ppcemu_state *state, uint rA, uint rB);
extern void do_dcbi(struct _ppcemu_state *state, uint rA, uint rB);
extern void do_icbi(struct _ppcemu_state *state, uint rA, uint rB);
extern void do_dcbz(struct _ppcemu_state *state, uint rA, uint rB);
extern void do_dcbz_l(struct _ppcemu_state *state, uint rA, uint rB);
extern void do_dcbt(struct _ppcemu_state *state, uint rA, uint rB);

/* conditionals */
extern void do_cmpi(struct _ppcemu_state *state, uint crfD, uint rA, u16 simm);
extern void do_cmpli(struct _ppcemu_state *state, uint crfD, uint rA, u16 uimm);
extern void do_cmp(struct _ppcemu_state *state, uint crfD, uint rA, uint rB);
extern void do_cmpl(struct _ppcemu_state *state, uint crfD, uint rA, uint rB);
extern void do_mfcr(struct _ppcemu_state *state, uint rD);
extern void do_mcrf(struct _ppcemu_state *state, uint crfD, uint crfS);
extern void do_mtcrf(struct _ppcemu_state *state, uint rS, uint crm);
extern void do_crand(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_crandc(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_creqv(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_crnand(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_crnor(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_cror(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_crorc(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_crxor(struct _ppcemu_state *state, uint crbD, uint crbA, uint crbB);
extern void do_tw_common(struct _ppcemu_state *state, uint TO, uint rA, i32 val);
#define do_twi(s, TO, rA, simm) do_tw_common(s, TO, rA, (i32)(i16)simm)
#define do_tw(s, TO, rA, rB) do_tw_common(s, TO, rA, (i32)s->gpr[rB])

/* Floating Point */
extern u32 do_lf_common(struct _ppcemu_state *state, uint frD, uint rA, i32 d, uint width);
#define do_lfs(s, frD, rA, d) do_lf_common(s, frD, rA, (i32)(i16)d, 4)
#define do_lfd(s, frD, rA, d) do_lf_common(s, frD, rA, (i32)(i16)d, 8)
#define do_lfsx(s, frD, rA, rB) do_lf_common(s, frD, rA, (i32)s->gpr[rB], 4)
#define do_lfdx(s, frD, rA, rB) do_lf_common(s, frD, rA, (i32)s->gpr[rB], 8)
extern u32 do_stf_common(struct _ppcemu_state *state, uint frS, uint rA, i32 d, uint width, bool convert);
#define do_stfs(s, frS, rA, d) do_stf_common(s, frS, rA, (i32)(i16)d, 4, true)
#define do_stfsx(s, frS, rA, rB) do_stf_common(s, frS, rA, (i32)s->gpr[rB], 4, true)
#define do_stfd(s, frS, rA, d) do_stf_common(s, frS, rA, (i32)(i16)d, 8, false)
#define do_stfdx(s, frS, rA, rB) do_stf_common(s, frS, rA, (i32)s->gpr[rB], 8, false)
#define do_stfiwx(s, frS, rA, rB) do_stf_common(s, frS, rA, (i32)s->gpr[rB], 4, false)
extern void do_fmr(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_mtfsf(struct _ppcemu_state *state, uint FM, uint frB, uint Rc);
extern void do_mtfsfi(struct _ppcemu_state *state, uint crfD, uint IMM, uint Rc);
extern void do_mtfsbN(struct _ppcemu_state *state, uint crbD, uint set, uint Rc);
#define do_mtfsb0(state, crbD, Rc) do_mtfsbN(state, crbD, 0, Rc)
#define do_mtfsb1(state, crbD, Rc) do_mtfsbN(state, crbD, 1, Rc)
extern void do_fctiwz(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_frsp(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_fmul_common(struct _ppcemu_state *state, uint frD, uint frA, uint frC, uint Rc, uint width);
#define do_fmul(s, frD, frA, frC, Rc) do_fmul_common(s, frD, frA, frC, Rc, 8)
#define do_fmuls(s, frD, frA, frC, Rc) do_fmul_common(s, frD, frA, frC, Rc, 4)
extern void do_fadd_common(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc, uint width);
#define do_fadd(s, frD, frA, frB, Rc) do_fadd_common(s, frD, frA, frB, Rc, 8)
#define do_fadds(s, frD, frA, frB, Rc) do_fadd_common(s, frD, frA, frB, Rc, 4)
extern void do_fmadd_common(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc, uint width);
#define do_fmadd(s, frD, frA, frB, frC, Rc) do_fmadd_common(s, frD, frA, frB, frC, Rc, 8)
#define do_fmadds(s, frD, frA, frB, frC, Rc) do_fmadd_common(s, frD, frA, frB, frC, Rc, 4)
extern void do_fmsub_common(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc, uint width);
extern void do_fnmsub_common(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc, uint width);
#define do_fmsub(s, frD, frA, frB, frC, Rc) do_fmsub_common(s, frD, frA, frB, frC, Rc, 8)
#define do_fmsubs(s, frD, frA, frB, frC, Rc) do_fmsub_common(s, frD, frA, frB, frC, Rc, 4)
#define do_fnmsub(s, frD, frA, frB, frC, Rc) do_fnmsub_common(s, frD, frA, frB, frC, Rc, 8)
#define do_fnmsubs(s, frD, frA, frB, frC, Rc) do_fnmsub_common(s, frD, frA, frB, frC, Rc, 4)
extern void do_fdiv_common(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc, uint width);
#define do_fdiv(s, frD, frA, frB, Rc) do_fdiv_common(s, frD, frA, frB, Rc, 8)
#define do_fdivs(s, frD, frA, frB, Rc) do_fdiv_common(s, frD, frA, frB, Rc, 4)
extern void do_fsub_common(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc, uint width);
#define do_fsub(s, frD, frA, frB, Rc) do_fsub_common(s, frD, frA, frB, Rc, 8)
#define do_fsubs(s, frD, frA, frB, Rc) do_fsub_common(s, frD, frA, frB, Rc, 4)
extern void do_fcmpu(struct _ppcemu_state *state, uint crfD, uint frA, uint frB);
extern void do_fcmpo(struct _ppcemu_state *state, uint crfD, uint frA, uint frB);
extern void do_fneg(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_fabs(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_frsqrte(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_fnmadd_common(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc, uint width);
#define do_fnmadd(s, frD, frA, frB, frC, Rc) do_fnmadd_common(s, frD, frA, frB, frC, Rc, 8)
#define do_fnmadds(s, frD, frA, frB, frC, Rc) do_fnmadd_common(s, frD, frA, frB, frC, Rc, 4)
extern void do_fres(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_fsel(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_mffs(struct _ppcemu_state *state, uint frD, uint Rc);

/* memory */
extern u32 do_basic_store_slow(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 d, enum virt2phys_err *err_out);
static __inline__ __attribute__((always_inline)) u32 do_basic_store(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 d, enum virt2phys_err *err_out) {
	u32 ea = (rA ? state->gpr[rA] : 0) + (i32)(i16)d;

	if (likely(ppcemu_store_hit(state, len, ea, state->gpr[rS]))) {
		if (err_out)
			*err_out = V2P_SUCCESS;
		return ea;
	}

	return do_basic_store_slow(state, len, rS, rA, d, err_out);
}
extern u32 do_indexed_store_slow(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 rB, enum virt2phys_err *err_out);
static __inline__ __attribute__((always_inline)) u32 do_indexed_store(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 rB, enum virt2phys_err *err_out) {
	u32 ea = (rA ? state->gpr[rA] : 0) + state->gpr[rB];

	if (likely(ppcemu_store_hit(state, len, ea, state->gpr[rS]))) {
		if (err_out)
			*err_out = V2P_SUCCESS;
		return ea;
	}

	return do_indexed_store_slow(state, len, rS, rA, rB, err_out);
}
extern u32 do_indexed_store_brev(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 rB);
static __inline__ void do_basic_store_update(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 d) {
	enum virt2phys_err err;
	u32 ea = do_basic_store(state, len, rS, rA, d, &err);

	if (err == V2P_SUCCESS)
		state->gpr[rA] = ea;
}
static __inline__ void do_indexed_store_update(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 rB) {
	enum virt2phys_err err;
	u32 ea = do_indexed_store(state, len, rS, rA, rB, &err);

	if (err == V2P_SUCCESS)
		state->gpr[rA] = ea;
}
static __inline__ u32 do_indexed_store_conditional(struct _ppcemu_state *state, uint len, uint rS, uint rA, uint rB) {
	u32 ea = (rA == 0 ? 0 : state->gpr[rA]) + state->gpr[rB];
	bool success = state->reserve;
	u32 cr0 = !!(state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_XER)] & PPCEMU_XER_SO);

	/* A store-conditional attempt always consumes the reservation. */
	state->reserve = false;
	if (success)
		cr0 |= 2; /* CR0[EQ] */
	cr_set_field(state, 0, cr0);

	if (success)
		return do_indexed_store(state, len, rS, rA, rB, NULL);
	return ea;
}
extern void do_stmw(struct _ppcemu_state *state, uint rS, uint rA, u16 d);

extern enum virt2phys_err do_basic_load_slow(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint d, u32 *ea_out);
static __inline__ __attribute__((always_inline)) enum virt2phys_err do_basic_load(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint d, u32 *ea_out) {
	u32 ea = (rA ? state->gpr[rA] : 0) + (i32)(i16)d;

	if (likely(ppcemu_load_hit(state, len, ea, &state->gpr[rD]))) {
		if (ea_out)
			*ea_out = ea;
		return V2P_SUCCESS;
	}

	return do_basic_load_slow(state, len, rD, rA, d, ea_out);
}
extern enum virt2phys_err do_indexed_load_slow(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB, u32 *ea_out);
static __inline__ __attribute__((always_inline)) enum virt2phys_err do_indexed_load(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB, u32 *ea_out) {
	u32 ea = (rA ? state->gpr[rA] : 0) + state->gpr[rB];

	if (likely(ppcemu_load_hit(state, len, ea, &state->gpr[rD]))) {
		if (ea_out)
			*ea_out = ea;
		return V2P_SUCCESS;
	}

	return do_indexed_load_slow(state, len, rD, rA, rB, ea_out);
}
extern enum virt2phys_err do_indexed_load_brev(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB, u32 *ea_out);
static __inline__ enum virt2phys_err do_basic_load_update(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint d) {
	u32 ea;
	enum virt2phys_err ret = do_basic_load(state, len, rD, rA, d, &ea);

	if (ret == V2P_SUCCESS)
		state->gpr[rA] = ea;

	return ret;
}
static __inline__ enum virt2phys_err do_basic_load_signext(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint d) {
	enum virt2phys_err ret = do_basic_load(state, len, rD, rA, d, NULL);
	if (ret != V2P_SUCCESS)
		return ret;

	if (len == 2)
		state->gpr[rD] = (i32)(i16)state->gpr[rD];
	else if (len == 1)
		state->gpr[rD] = (i32)(i16)(i8)state->gpr[rD];

	return ret;
}
static __inline__ enum virt2phys_err do_basic_load_signext_update(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint d) {
	u32 ea;
	enum virt2phys_err ret = do_basic_load(state, len, rD, rA, d, &ea);
	if (ret != V2P_SUCCESS)
		return ret;

	if (len == 2)
		state->gpr[rD] = (i32)(i16)state->gpr[rD];
	else if (len == 1)
		state->gpr[rD] = (i32)(i16)(i8)state->gpr[rD];

	state->gpr[rA] = ea;
	return ret;
}
static __inline__ enum virt2phys_err do_indexed_load_update(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB) {
	u32 ea;
	enum virt2phys_err ret = do_indexed_load(state, len, rD, rA, rB, &ea);

	if (ret == V2P_SUCCESS)
		state->gpr[rA] = ea;

	return ret;
}
static __inline__ enum virt2phys_err do_indexed_load_signext(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB) {
	enum virt2phys_err ret = do_indexed_load(state, len, rD, rA, rB, NULL);
	if (ret != V2P_SUCCESS)
		return ret;

	if (len == 2)
		state->gpr[rD] = (i32)(i16)state->gpr[rD];
	else if (len == 1)
		state->gpr[rD] = (i32)(i16)(i8)state->gpr[rD];

	return ret;
}
static __inline__ enum virt2phys_err do_indexed_load_signext_update(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB) {
	u32 ea;
	enum virt2phys_err ret = do_indexed_load(state, len, rD, rA, rB, &ea);
	if (ret != V2P_SUCCESS)
		return ret;

	if (len == 2)
		state->gpr[rD] = (i32)(i16)state->gpr[rD];
	else if (len == 1)
		state->gpr[rD] = (i32)(i16)(i8)state->gpr[rD];

	state->gpr[rA] = ea;
	return ret;
}
static __inline__ enum virt2phys_err do_indexed_load_conditional(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB) {
	u32 ea;
	enum virt2phys_err ret = do_indexed_load(state, len, rD, rA, rB, &ea);

	if (ret != V2P_SUCCESS) {
		state->reserve = false;
		return ret;
	}

	state->reserve = true;
	state->reserve_addr = ea;
	return V2P_SUCCESS;
}
extern void do_lmw(struct _ppcemu_state *state, uint rD, uint rA, u16 d);
extern void do_stswi(struct _ppcemu_state *state, uint rS, uint rA, uint NB);
extern void do_lswi(struct _ppcemu_state *state, uint rD, uint rA, uint NB);

/* MSR */
extern void do_mtmsr(struct _ppcemu_state *state, uint rS);
extern void do_mfmsr(struct _ppcemu_state *state, uint rD);

/* Paired Singles */
extern void do_psq_l(struct _ppcemu_state *state, uint frD, uint rA, uint W, uint PSQ, u16 d, bool update);
extern void do_psq_st(struct _ppcemu_state *state, uint frS, uint rA, uint W, uint PSQ, u16 d, bool update);
extern void do_psq_lx(struct _ppcemu_state *state, uint frD, uint rA, uint rB, uint W, uint PSQ);
extern void do_psq_lux(struct _ppcemu_state *state, uint frD, uint rA, uint rB, uint W, uint PSQ);
extern void do_psq_stx(struct _ppcemu_state *state, uint frS, uint rA, uint rB, uint W, uint PSQ);
extern void do_psq_stux(struct _ppcemu_state *state, uint frS, uint rA, uint rB, uint W, uint PSQ);
extern void do_ps_merge00(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc);
extern void do_ps_merge01(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc);
extern void do_ps_merge10(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc);
extern void do_ps_merge11(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc);
extern void do_ps_mr(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_ps_sum0(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_ps_sum1(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_ps_muls0(struct _ppcemu_state *state, uint frD, uint frA, uint frC, uint Rc);
extern void do_ps_muls1(struct _ppcemu_state *state, uint frD, uint frA, uint frC, uint Rc);
extern void do_ps_madds0(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_ps_madds1(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_ps_mul(struct _ppcemu_state *state, uint frD, uint frA, uint frC, uint Rc);
extern void do_ps_madd(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_ps_msub(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_ps_neg(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_ps_rsqrte(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_ps_res(struct _ppcemu_state *state, uint frD, uint frB, uint Rc);
extern void do_ps_sub(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc);
extern void do_ps_cmpo0(struct _ppcemu_state *state, uint crfD, uint frA, uint frB);
extern void do_ps_add(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc);
extern void do_ps_nmsub(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);
extern void do_ps_nmadd(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc);

/* Segment Registers */
extern void do_mtsr(struct _ppcemu_state *state, uint sreg, uint rS);
#define do_mtsrin(s, rS, rB) do_mtsr(s, s->gpr[rB] >> 28, rS)
extern void do_mfsr(struct _ppcemu_state *state, uint sreg, uint rD);
#define do_mfsrin(s, rD, rB) do_mfsr(s, s->gpr[rB] >> 28, rD)

/* SPRs */
extern void do_mtspr(struct _ppcemu_state *state, uint rS, uint sprn);
extern void do_mfspr(struct _ppcemu_state *state, uint rD, uint sprn);

#endif /* _LIBPPCEMU_INTERNAL_INSTR_H */
