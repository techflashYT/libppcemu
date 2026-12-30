/*
 * libppcemu - Internal Headers - Floating Point
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_INTERNAL_FP_H
#define _LIBPPCEMU_INTERNAL_FP_H

#include "state.h"

/* float32 mantissa is 23 bits wide; its MSB (bit 22) is the QNaN/SNaN marker */
#define FRAC_MSB 0x00400000u
#define IS_NAN(x) (((x >> 23) & 0xffu) == 0xffu && (x & 0x7fffffu) != 0u)
#define IS_SNAN(x) (IS_NAN(x) && (x & FRAC_MSB) == 0u)
#define IS_QNAN(x) (IS_NAN(x) && (x & FRAC_MSB) == FRAC_MSB)

/* FPSCR bits */
#define FPSCR_ZX     (1u << (31 - 5))
#define FPSCR_VXSNAN (1u << (31 - 7))
#define FPSCR_VXVC   (1u << (31 - 12))
#define FPSCR_VE     (1u << (31 - 24))

/* call before writing a double to an FPR */
static __inline__ void fpr_save_ps1(struct _ppcemu_state *state, uint fr) {
	if (state->fpr_is_ps[fr])
		state->fpr_ps1[fr] = (u32)state->fpr[fr].u64;
	state->fpr_is_ps[fr] = false;
}

/* call before writing a single lane of an FPR */
static __inline__ void fpr_to_ps(struct _ppcemu_state *state, uint fr) {
	union {
		float f;
		u32 u;
	} ps0;

	if (state->fpr_is_ps[fr])
		return;

	ps0.f = (float)state->fpr[fr].dblPrec;
	state->fpr[fr].u64 = ((u64)ps0.u << 32) | state->fpr_ps1[fr];
	state->fpr_is_ps[fr] = true;
}

#endif /* _LIBPPCEMU_INTERNAL_FP_H */
