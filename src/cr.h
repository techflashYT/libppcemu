/*
 * libppcemu - Internal Headers - Condition Register
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_INTERNAL_CR_H
#define _LIBPPCEMU_INTERNAL_CR_H

#include <ppcemu/spr.h>
#include "types.h"
#include "state.h"

#define CR0_LT (1u << 31)
#define CR0_GT (1u << 30)
#define CR0_EQ (1u << 29)
#define CR0_SO (1u << 28)

static __inline__ uint cr_get_bit(struct _ppcemu_state *state, uint bit) {
	return (state->cr >> bit) & 1;
}

static __inline__ void cr_set_bit(struct _ppcemu_state *state, uint bit, bool set) {
	u32 mask = 1u << bit;
	state->cr = set ? (state->cr | mask) : (state->cr & ~mask);
}

static __inline__ void cr_set_field(struct _ppcemu_state *state, uint field, u32 val) {
	u32 mask = 15u << ((7 - field) * 4);
	state->cr &= ~mask;
	state->cr |= ((val & 15u) << ((7 - field) * 4));
}

static __inline__ u32 cr_get_field(struct _ppcemu_state *state, uint field) {
	u32 mask = 15u << ((7 - field) * 4);
	return (state->cr & mask) >> ((7 - field) * 4);
}

static __inline__ void update_cr0(struct _ppcemu_state *state, u32 val) {
	u8 cr0, xer_so;
	u32 xer = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_XER)];
	xer_so = (xer & PPCEMU_XER_SO) >> PPCEMU_XER_SO_SHIFT;

	cr0 = /* LT */ (((i32)val < 0) << 3) |
	      /* GT */ (((i32)val > 0) << 2) |
	      /* EQ */ ((val == 0) << 1)     |
	      /* SO */ xer_so;

	cr_set_field(state, 0, cr0);
}


#endif /* _LIBPPCEMU_INTERNAL_CR_H */
