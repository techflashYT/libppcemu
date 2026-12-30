/*
 * libppcemu - PowerPC Instruction handling - Paired Singles
 *
 * Copyright (C) 2026 Techflash
 *
 * Quantization and dequantization tables adapted from Dolphin Emulator:
 * Source/Core/Core/PowerPC/Interpreter/Interpreter_LoadStorePaired.cpp
 * Copyright 2008 Dolphin Emulator Project
 */

#define LOG_LEVEL misc_loglevel
#include <math.h>
#include <limits.h>
#include <ppcemu/endian.h>
#include <ppcemu/spr.h>
#include "../caps.h"
#include "../cr.h"
#include "../exception.h"
#include "../fp.h"
#include "../log.h"
#include "../mem.h"
#include "../state.h"

/* 2^n, without C99's long long constants */
#define BIT64(n) ((u64)1 << (n))

/* dequantize table */
static const float dequantize_table[] = {
    1.0 / BIT64(0),     1.0 / BIT64(1),     1.0 / BIT64(2),     1.0 / BIT64(3),
    1.0 / BIT64(4),     1.0 / BIT64(5),     1.0 / BIT64(6),     1.0 / BIT64(7),
    1.0 / BIT64(8),     1.0 / BIT64(9),     1.0 / BIT64(10),    1.0 / BIT64(11),
    1.0 / BIT64(12),    1.0 / BIT64(13),    1.0 / BIT64(14),    1.0 / BIT64(15),
    1.0 / BIT64(16),    1.0 / BIT64(17),    1.0 / BIT64(18),    1.0 / BIT64(19),
    1.0 / BIT64(20),    1.0 / BIT64(21),    1.0 / BIT64(22),    1.0 / BIT64(23),
    1.0 / BIT64(24),    1.0 / BIT64(25),    1.0 / BIT64(26),    1.0 / BIT64(27),
    1.0 / BIT64(28),    1.0 / BIT64(29),    1.0 / BIT64(30),    1.0 / BIT64(31),
    BIT64(32),          BIT64(31),          BIT64(30),          BIT64(29),
    BIT64(28),          BIT64(27),          BIT64(26),          BIT64(25),
    BIT64(24),          BIT64(23),          BIT64(22),          BIT64(21),
    BIT64(20),          BIT64(19),          BIT64(18),          BIT64(17),
    BIT64(16),          BIT64(15),          BIT64(14),          BIT64(13),
    BIT64(12),          BIT64(11),          BIT64(10),          BIT64(9),
    BIT64(8),           BIT64(7),           BIT64(6),           BIT64(5),
    BIT64(4),           BIT64(3),           BIT64(2),           BIT64(1),
};

/* quantize table */
static const float quantize_table[] = {
    BIT64(0),           BIT64(1),           BIT64(2),           BIT64(3),
    BIT64(4),           BIT64(5),           BIT64(6),           BIT64(7),
    BIT64(8),           BIT64(9),           BIT64(10),          BIT64(11),
    BIT64(12),          BIT64(13),          BIT64(14),          BIT64(15),
    BIT64(16),          BIT64(17),          BIT64(18),          BIT64(19),
    BIT64(20),          BIT64(21),          BIT64(22),          BIT64(23),
    BIT64(24),          BIT64(25),          BIT64(26),          BIT64(27),
    BIT64(28),          BIT64(29),          BIT64(30),          BIT64(31),
    1.0 / BIT64(32),    1.0 / BIT64(31),    1.0 / BIT64(30),    1.0 / BIT64(29),
    1.0 / BIT64(28),    1.0 / BIT64(27),    1.0 / BIT64(26),    1.0 / BIT64(25),
    1.0 / BIT64(24),    1.0 / BIT64(23),    1.0 / BIT64(22),    1.0 / BIT64(21),
    1.0 / BIT64(20),    1.0 / BIT64(19),    1.0 / BIT64(18),    1.0 / BIT64(17),
    1.0 / BIT64(16),    1.0 / BIT64(15),    1.0 / BIT64(14),    1.0 / BIT64(13),
    1.0 / BIT64(12),    1.0 / BIT64(11),    1.0 / BIT64(10),    1.0 / BIT64(9),
    1.0 / BIT64(8),     1.0 / BIT64(7),     1.0 / BIT64(6),     1.0 / BIT64(5),
    1.0 / BIT64(4),     1.0 / BIT64(3),     1.0 / BIT64(2),     1.0 / BIT64(1),
};

/*
 * Paired Single lane access.  ps0 lives in the high 32 bits of the FPR's
 * u64, ps1 in the low 32 bits, per the PPC bit-numbering.
 */
union ps_bits {
	u32 u;
	float f;
};

enum ps_lane {
	PS_LANE_0 = 0,
	PS_LANE_1 = 1
};

static __inline__ u32 ps_get_u32(struct _ppcemu_state *state, uint fr, enum ps_lane lane) {
	union ps_bits b;

	if (!state->fpr_is_ps[fr]) {
		if (lane == PS_LANE_1)
			return state->fpr_ps1[fr];

		b.f = (float)state->fpr[fr].dblPrec;
		return b.u;
	}

	if (lane == PS_LANE_0)
		return (u32)(state->fpr[fr].u64 >> 32);

	return (u32)state->fpr[fr].u64;
}

static __inline__ float ps_get_f32(struct _ppcemu_state *state, uint fr, enum ps_lane lane) {
	union ps_bits b;

	b.u = ps_get_u32(state, fr, lane);
	return b.f;
}

static __inline__ void ps_set_u32(struct _ppcemu_state *state, uint fr, enum ps_lane lane, u32 val) {
	fpr_to_ps(state, fr);
	if (lane == PS_LANE_0)
		state->fpr[fr].u64 = ((u64)val << 32) | (u32)state->fpr[fr].u64;
	else
		state->fpr[fr].u64 = (state->fpr[fr].u64 & ((u64)0xffffffffu << 32)) | val;
}

static __inline__ void ps_set_f32(struct _ppcemu_state *state, uint fr, enum ps_lane lane, float val) {
	union ps_bits b;

	b.f = val;
	ps_set_u32(state, fr, lane, b.u);
}


#define PS_ENFORCE_CAP_LS_RET(instr, ret) \
	if (!(state->msr & PPCEMU_MSR_FP)) { \
		exception_fire(state, EXCEPTION_FP_UNAV); \
		ret; \
	} \
	if (!(state->caps & CAPS_PS_LD_ST)) { \
		warn(instr " on CPU w/o PS Load/Store support"); \
		exception_fire(state, EXCEPTION_PROGRAM); \
		ret; \
	} \
	if (state->caps & CAPS_HID2_GEKKO) { \
		hid2 = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_HID2_GEKKO)]; \
		if ((u32)(hid2 & (PPCEMU_HID2_PSE | PPCEMU_HID2_BW_LSQE)) != (u32)(PPCEMU_HID2_PSE | PPCEMU_HID2_BW_LSQE)) { \
			exception_fire(state, EXCEPTION_PROGRAM); \
			ret; \
		} \
	}

#define PS_ENFORCE_CAP_IDX_RET(instr, ret) \
	if (!(state->msr & PPCEMU_MSR_FP)) { \
		exception_fire(state, EXCEPTION_FP_UNAV); \
		ret; \
	} \
	if (!(state->caps & CAPS_PS_IDX)) { \
		warn(instr " on CPU w/o PS Indexed support"); \
		exception_fire(state, EXCEPTION_PROGRAM); \
		ret; \
	} \
	if (state->caps & CAPS_HID2_GEKKO) { \
		hid2 = state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_HID2_GEKKO)]; \
		if (!(hid2 & PPCEMU_HID2_PSE)) { \
			exception_fire(state, EXCEPTION_PROGRAM); \
			ret; \
		} \
	}

#define PS_ENFORCE_CAP_IDX(instr) PS_ENFORCE_CAP_IDX_RET(instr, return)
#define PS_ENFORCE_CAP_LS(instr) PS_ENFORCE_CAP_LS_RET(instr, return)


static bool psq_load(struct _ppcemu_state *state, uint frD, u32 ea, uint W, uint PSQ) {
	u32 gqr, ld_scale;
	u16 u16Val;
	i16 i16Val;
	u8 u8Val;
	i8 i8Val;
	enum ppcemu_gqr_quantization_type ld_type;
	enum virt2phys_err v2p_err;
	union ps_bits ps0, ps1;

	/* determine load quantization type */
	gqr = state->sprs[ppcemu_gqrn_to_spr_idx(PSQ)];
	ld_type = (enum ppcemu_gqr_quantization_type)((gqr & PPCEMU_GQR_LD_TYPE) >> PPCEMU_GQR_LD_TYPE_SHIFT);
	ld_scale = (gqr & PPCEMU_GQR_LD_SCALE) >> PPCEMU_GQR_LD_SCALE_SHIFT;

	if (W) /* read unpaired */
		ps1.f = 1.0f;

	switch (ld_type) {
	case PPCEMU_GQR_QUANTIZATION_SINGLE: {
		v2p_err = _do_basic_load(state, 4, ea, &ps0.u);
		if (v2p_err != V2P_SUCCESS)
			return false;
		if (!W) {
			v2p_err = _do_basic_load(state, 4, ea + 4, &ps1.u);
			if (v2p_err != V2P_SUCCESS)
				return false;
			ps1.u = ppcemu_be32_to_cpu(ps1.u);
		}

		ps_set_u32(state, frD, PS_LANE_0, ppcemu_be32_to_cpu(ps0.u));
		ps_set_u32(state, frD, PS_LANE_1, ps1.u);
		state->fpr_is_ps[frD] = true;
		break;
	}
	case PPCEMU_GQR_QUANTIZATION_U8: {
		v2p_err = _do_basic_load(state, 1, ea, &u8Val);
		if (v2p_err != V2P_SUCCESS)
			return false;

		ps0.f = ((float)u8Val) * dequantize_table[ld_scale];
		if (!W) {
			v2p_err = _do_basic_load(state, 1, ea + 1, &u8Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
			ps1.f = ((float)u8Val) * dequantize_table[ld_scale];
		}

		ps_set_f32(state, frD, PS_LANE_0, ps0.f);
		ps_set_f32(state, frD, PS_LANE_1, ps1.f);
		state->fpr_is_ps[frD] = true;
		break;
	}
	case PPCEMU_GQR_QUANTIZATION_U16: {
		v2p_err = _do_basic_load(state, 2, ea, &u16Val);
		if (v2p_err != V2P_SUCCESS)
			return false;

		u16Val = ppcemu_be16_to_cpu(u16Val);
		ps0.f = ((float)u16Val) * dequantize_table[ld_scale];
		if (!W) {
			v2p_err = _do_basic_load(state, 2, ea + 2, &u16Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
			u16Val = ppcemu_be16_to_cpu(u16Val);
			ps1.f = ((float)u16Val) * dequantize_table[ld_scale];
		}

		ps_set_f32(state, frD, PS_LANE_0, ps0.f);
		ps_set_f32(state, frD, PS_LANE_1, ps1.f);
		state->fpr_is_ps[frD] = true;
		break;
	}
	case PPCEMU_GQR_QUANTIZATION_I8: {
		v2p_err = _do_basic_load(state, 1, ea, &i8Val);
		if (v2p_err != V2P_SUCCESS)
			return false;

		ps0.f = ((float)i8Val) * dequantize_table[ld_scale];
		if (!W) {
			v2p_err = _do_basic_load(state, 1, ea + 1, &i8Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
			ps1.f = ((float)i8Val) * dequantize_table[ld_scale];
		}

		ps_set_f32(state, frD, PS_LANE_0, ps0.f);
		ps_set_f32(state, frD, PS_LANE_1, ps1.f);
		state->fpr_is_ps[frD] = true;
		break;
	}
	case PPCEMU_GQR_QUANTIZATION_I16: {
		v2p_err = _do_basic_load(state, 2, ea, &i16Val);
		if (v2p_err != V2P_SUCCESS)
			return false;

		i16Val = ppcemu_be16_to_cpu(i16Val);
		ps0.f = ((float)i16Val) * dequantize_table[ld_scale];
		if (!W) {
			v2p_err = _do_basic_load(state, 2, ea + 2, &i16Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
			i16Val = ppcemu_be16_to_cpu(i16Val);
			ps1.f = ((float)i16Val) * dequantize_table[ld_scale];
		}

		ps_set_f32(state, frD, PS_LANE_0, ps0.f);
		ps_set_f32(state, frD, PS_LANE_1, ps1.f);
		state->fpr_is_ps[frD] = true;
		break;
	}
	default: {
		error("Unimplemented psq_l quantization: %u\r\n", ld_type);
		exception_fire(state, EXCEPTION_PROGRAM);
		return false;
	}
	}

	return true;
}

static bool psq_store(struct _ppcemu_state *state, uint frS, u32 ea, uint W, uint PSQ) {
	u32 gqr, st_scale;
	u16 u16Val;
	i16 i16Val;
	u8 u8Val;
	i8 i8Val;
	enum ppcemu_gqr_quantization_type st_type;
	enum virt2phys_err v2p_err;
	union ps_bits ps0, ps1;

	/* determine load quantization type */
	gqr = state->sprs[ppcemu_gqrn_to_spr_idx(PSQ)];
	st_type = (enum ppcemu_gqr_quantization_type)((gqr & PPCEMU_GQR_ST_TYPE) >> PPCEMU_GQR_ST_TYPE_SHIFT);
	st_scale = (gqr & PPCEMU_GQR_ST_SCALE) >> PPCEMU_GQR_ST_SCALE_SHIFT;

	switch (st_type) {
	case PPCEMU_GQR_QUANTIZATION_SINGLE: {
		ps0.u = ppcemu_cpu_to_be32(ps_get_u32(state, frS, PS_LANE_0));
		if (!W)
			ps1.u = ppcemu_cpu_to_be32(ps_get_u32(state, frS, PS_LANE_1));

		v2p_err = _do_basic_store(state, 4, ea, &ps0.u);
		if (v2p_err != V2P_SUCCESS)
			return false;
		if (!W) {
			v2p_err = _do_basic_store(state, 4, ea + 4, &ps1.u);
			if (v2p_err != V2P_SUCCESS)
				return false;
		}

		break;
	}
	case PPCEMU_GQR_QUANTIZATION_U8: {
		ps0.f = ps_get_f32(state, frS, PS_LANE_0);
		ps0.f *= quantize_table[st_scale];

		if (ps0.f > UCHAR_MAX)
			ps0.f = (float)UCHAR_MAX;
		if (ps0.f < 0.0f)
			ps0.f = 0.0f;

		u8Val = (u8)ps0.f;
		if (!W) {
			ps1.f = ps_get_f32(state, frS, PS_LANE_1);
			ps1.f *= quantize_table[st_scale];

			if (ps1.f > UCHAR_MAX)
				ps1.f = (float)UCHAR_MAX;
			if (ps1.f < 0.0f)
				ps1.f = 0.0f;
		}

		v2p_err = _do_basic_store(state, 1, ea, &u8Val);
		if (v2p_err != V2P_SUCCESS)
			return false;
		if (!W) {
			u8Val = (u8)ps1.f;
			v2p_err = _do_basic_store(state, 1, ea + 1, &u8Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
		}

		break;
	}
	case PPCEMU_GQR_QUANTIZATION_I8: {
		ps0.f = ps_get_f32(state, frS, PS_LANE_0);
		ps0.f *= quantize_table[st_scale];

		if (ps0.f > SCHAR_MAX)
			ps0.f = (float)SCHAR_MAX;
		if (ps0.f < SCHAR_MIN)
			ps0.f = SCHAR_MIN;

		i8Val = (i8)ps0.f;
		if (!W) {
			ps1.f = ps_get_f32(state, frS, PS_LANE_1);
			ps1.f *= quantize_table[st_scale];

			if (ps1.f > SCHAR_MAX)
				ps1.f = (float)SCHAR_MAX;
			if (ps1.f < SCHAR_MIN)
				ps1.f = (float)SCHAR_MIN;
		}

		v2p_err = _do_basic_store(state, 1, ea, &i8Val);
		if (v2p_err != V2P_SUCCESS)
			return false;
		if (!W) {
			i8Val = (i8)ps1.f;
			v2p_err = _do_basic_store(state, 1, ea + 1, &i8Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
		}

		break;
	}
	case PPCEMU_GQR_QUANTIZATION_U16: {
		ps0.f = ps_get_f32(state, frS, PS_LANE_0);
		ps0.f *= quantize_table[st_scale];

		if (ps0.f > USHRT_MAX)
			ps0.f = (float)USHRT_MAX;
		if (ps0.f < 0.0f)
			ps0.f = 0.0f;

		u16Val = ppcemu_cpu_to_be16((u16)ps0.f);
		if (!W) {
			ps1.f = ps_get_f32(state, frS, PS_LANE_1);
			ps1.f *= quantize_table[st_scale];

			if (ps1.f > USHRT_MAX)
				ps1.f = (float)USHRT_MAX;
			if (ps1.f < 0.0f)
				ps1.f = 0.0f;
		}

		v2p_err = _do_basic_store(state, 2, ea, &u16Val);
		if (v2p_err != V2P_SUCCESS)
			return false;
		if (!W) {
			u16Val = ppcemu_cpu_to_be16((u16)ps1.f);
			v2p_err = _do_basic_store(state, 2, ea + 2, &u16Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
		}

		break;
	}
	case PPCEMU_GQR_QUANTIZATION_I16: {
		ps0.f = ps_get_f32(state, frS, PS_LANE_0);
		ps0.f *= quantize_table[st_scale];

		if (ps0.f > SHRT_MAX)
			ps0.f = (float)SHRT_MAX;
		if (ps0.f < SHRT_MIN)
			ps0.f = SHRT_MIN;

		i16Val = ppcemu_cpu_to_be16((i16)ps0.f);
		if (!W) {
			ps1.f = ps_get_f32(state, frS, PS_LANE_1);
			ps1.f *= quantize_table[st_scale];

			if (ps1.f > SHRT_MAX)
				ps1.f = (float)SHRT_MAX;
			if (ps1.f < SHRT_MIN)
				ps1.f = (float)SHRT_MIN;
		}

		v2p_err = _do_basic_store(state, 2, ea, &i16Val);
		if (v2p_err != V2P_SUCCESS)
			return false;
		if (!W) {
			i16Val = ppcemu_cpu_to_be16((i16)ps1.f);
			v2p_err = _do_basic_store(state, 2, ea + 2, &i16Val);
			if (v2p_err != V2P_SUCCESS)
				return false;
		}

		break;
	}
	default: {
		error("Unimplemented psq_st quantization: %u\r\n", st_type);
		exception_fire(state, EXCEPTION_PROGRAM);
		return false;
	}
	}

	return true;
}

void do_psq_l(struct _ppcemu_state *state, uint frD, uint rA, uint W, uint PSQ, u16 d, bool update) {
	u32 hid2, b, ea;
	i32 di32;
	i16 di16;

	PS_ENFORCE_CAP_LS("psq_l");
	if (update && !rA) {
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}

	di16 = (i16)(d << 4);
	di16 >>= 4; /* sign extend 12->16 bit */
	di32 = (i32)di16; /* sign-extend 16->32 bit */

	if (rA)
		b = state->gpr[rA];
	else
		b = 0;

	ea = b + di32;

	if (psq_load(state, frD, ea, W, PSQ) && update)
		state->gpr[rA] = ea;
}

void do_psq_st(struct _ppcemu_state *state, uint frS, uint rA, uint W, uint PSQ, u16 d, bool update) {
	u32 hid2, b, ea;
	i32 di32;
	i16 di16;

	PS_ENFORCE_CAP_LS("psq_st");
	if (update && !rA) {
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}

	di16 = (i16)(d << 4);
	di16 >>= 4; /* sign extend 12->16 bit */
	di32 = (i32)di16; /* sign-extend 16->32 bit */

	if (rA)
		b = state->gpr[rA];
	else
		b = 0;

	ea = b + di32;

	if (psq_store(state, frS, ea, W, PSQ) && update)
		state->gpr[rA] = ea;
}

void do_psq_lx(struct _ppcemu_state *state, uint frD, uint rA, uint rB, uint W, uint PSQ) {
	u32 hid2, b;

	PS_ENFORCE_CAP_IDX("psq_lx");
	if (rA)
		b = state->gpr[rA];
	else
		b = 0;

	psq_load(state, frD, b + state->gpr[rB], W, PSQ);
}

void do_psq_lux(struct _ppcemu_state *state, uint frD, uint rA, uint rB, uint W, uint PSQ) {
	u32 hid2, ea;

	PS_ENFORCE_CAP_IDX("psq_lux");
	if (!rA) {
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}

	ea = state->gpr[rA] + state->gpr[rB];
	if (psq_load(state, frD, ea, W, PSQ))
		state->gpr[rA] = ea;
}

void do_psq_stx(struct _ppcemu_state *state, uint frS, uint rA, uint rB, uint W, uint PSQ) {
	u32 hid2, b;

	PS_ENFORCE_CAP_IDX("psq_stx");
	if (rA)
		b = state->gpr[rA];
	else
		b = 0;

	psq_store(state, frS, b + state->gpr[rB], W, PSQ);
}

void do_psq_stux(struct _ppcemu_state *state, uint frS, uint rA, uint rB, uint W, uint PSQ) {
	u32 hid2, ea;

	PS_ENFORCE_CAP_IDX("psq_stux");
	if (!rA) {
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}

	ea = state->gpr[rA] + state->gpr[rB];
	if (psq_store(state, frS, ea, W, PSQ))
		state->gpr[rA] = ea;
}

void do_ps_mr(struct _ppcemu_state *state, uint frD, uint frB, uint Rc) {
	u32 hid2, b0, b1;

	PS_ENFORCE_CAP_IDX("ps_mr");
	b0 = ps_get_u32(state, frB, PS_LANE_0);
	b1 = ps_get_u32(state, frB, PS_LANE_1);
	/* technically it's broken up into 2 moves but this is functionally what it does */
	state->fpr[frD].u64 = ((u64)b0 << 32) | b1;
	state->fpr_is_ps[frD] = true;

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_merge00(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc) {
	u32 hid2, a0, b0;

	PS_ENFORCE_CAP_IDX("ps_merge00");
	a0 = ps_get_u32(state, frA, PS_LANE_0);
	b0 = ps_get_u32(state, frB, PS_LANE_0);
	ps_set_u32(state, frD, PS_LANE_0, a0);
	ps_set_u32(state, frD, PS_LANE_1, b0);
	state->fpr_is_ps[frD] = true;

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_merge01(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc) {
	u32 hid2, a0, b1;

	PS_ENFORCE_CAP_IDX("ps_merge01");
	a0 = ps_get_u32(state, frA, PS_LANE_0);
	b1 = ps_get_u32(state, frB, PS_LANE_1);
	ps_set_u32(state, frD, PS_LANE_0, a0);
	ps_set_u32(state, frD, PS_LANE_1, b1);
	state->fpr_is_ps[frD] = true;

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_merge10(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc) {
	u32 hid2, a1, b0;

	PS_ENFORCE_CAP_IDX("ps_merge10");
	a1 = ps_get_u32(state, frA, PS_LANE_1);
	b0 = ps_get_u32(state, frB, PS_LANE_0);
	ps_set_u32(state, frD, PS_LANE_0, a1);
	ps_set_u32(state, frD, PS_LANE_1, b0);
	state->fpr_is_ps[frD] = true;

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_merge11(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc) {
	u32 hid2, a1, b1;

	PS_ENFORCE_CAP_IDX("ps_merge11");
	a1 = ps_get_u32(state, frA, PS_LANE_1);
	b1 = ps_get_u32(state, frB, PS_LANE_1);
	ps_set_u32(state, frD, PS_LANE_0, a1);
	ps_set_u32(state, frD, PS_LANE_1, b1);
	state->fpr_is_ps[frD] = true;

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_sum0(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2, c1;
	float a0, b1, d0;

	PS_ENFORCE_CAP_IDX("ps_sum1");

	/* doesn't need to be loaded into host FPR as we do no math with it */
	c1 = ps_get_u32(state, frC, PS_LANE_1);
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	d0 = a0 + b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_u32(state, frD, PS_LANE_1, c1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}


void do_ps_sum1(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2, c0;
	float a0, b1, d1;

	PS_ENFORCE_CAP_IDX("ps_sum1");

	/* doesn't need to be loaded into host FPR as we do no math with it */
	c0 = ps_get_u32(state, frC, PS_LANE_0);
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	d1 = a0 + b1;
	ps_set_u32(state, frD, PS_LANE_0, c0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_muls0(struct _ppcemu_state *state, uint frD, uint frA, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, c0, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_muls0");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	c0 = ps_get_f32(state, frC, PS_LANE_0);
	d0 = a0 * c0;
	d1 = a1 * c0;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_muls1(struct _ppcemu_state *state, uint frD, uint frA, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, c1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_muls1");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	c1 = ps_get_f32(state, frC, PS_LANE_1);
	d0 = a0 * c1;
	d1 = a1 * c1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_madds0(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, c0, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_madds0");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	c0 = ps_get_f32(state, frC, PS_LANE_0);
	d0 = (a0 * c0) + b0;
	d1 = (a1 * c0) + b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_madds1(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, c1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_madds1");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	c1 = ps_get_f32(state, frC, PS_LANE_1);
	d0 = (a0 * c1) + b0;
	d1 = (a1 * c1) + b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_mul(struct _ppcemu_state *state, uint frD, uint frA, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, c0, c1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_mul");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	c0 = ps_get_f32(state, frC, PS_LANE_0);
	c1 = ps_get_f32(state, frC, PS_LANE_1);
	d0 = a0 * c0;
	d1 = a1 * c1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_madd(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, c0, c1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_madd");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	c0 = ps_get_f32(state, frC, PS_LANE_0);
	c1 = ps_get_f32(state, frC, PS_LANE_1);
	d0 = (a0 * c0) + b0;
	d1 = (a1 * c1) + b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_msub(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, c0, c1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_msub");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	c0 = ps_get_f32(state, frC, PS_LANE_0);
	c1 = ps_get_f32(state, frC, PS_LANE_1);
	d0 = (a0 * c0) - b0;
	d1 = (a1 * c1) - b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_neg(struct _ppcemu_state *state, uint frD, uint frB, uint Rc) {
	u32 hid2;
	u32 b0, b1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_msub");
	b0 = ps_get_u32(state, frB, PS_LANE_0);
	b1 = ps_get_u32(state, frB, PS_LANE_1);
	d0 = b0 ^ (1u << 31);
	d1 = b1 ^ (1u << 31);
	ps_set_u32(state, frD, PS_LANE_0, d0);
	ps_set_u32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_sub(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_sub");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	d0 = a0 - b0;
	d1 = a1 - b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}


void do_ps_cmpo0(struct _ppcemu_state *state, uint crfD, uint frA, uint frB) {
	u32 hid2;
	u8 c;
	union ps_bits a0, b0;

	PS_ENFORCE_CAP_IDX("ps_cmpo0");
	a0.f = ps_get_f32(state, frA, PS_LANE_0);
	b0.f = ps_get_f32(state, frB, PS_LANE_0);

	if (IS_NAN(a0.u) || IS_NAN(b0.u)) {
		c = 1;

		if (IS_SNAN(a0.u) || IS_SNAN(b0.u)) {
			state->fpcsr |= FPSCR_VXSNAN;
			if ((state->fpcsr & FPSCR_VE) == 0)
				state->fpcsr |= FPSCR_VXVC;
		}
		else if (IS_QNAN(a0.u) || IS_QNAN(b0.u))
			state->fpcsr |= FPSCR_VXVC;
	}
	else if (a0.f < b0.f)
		c = 8;
	else if (a0.f > b0.f)
		c = 4;
	else
		c = 2;

	state->fpcsr &= ~0x0000f000u;
	state->fpcsr |= ((u32)c << 12);
	cr_set_field(state, crfD, c);
}

void do_ps_add(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_add");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	d0 = a0 + b0;
	d1 = a1 + b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_nmsub(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, c0, c1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_nmsub");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	c0 = ps_get_f32(state, frC, PS_LANE_0);
	c1 = ps_get_f32(state, frC, PS_LANE_1);
	d0 = -((a0 * c0) - b0);
	d1 = -((a1 * c1) - b1);
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_nmadd(struct _ppcemu_state *state, uint frD, uint frA, uint frB, uint frC, uint Rc) {
	u32 hid2;
	float a0, a1, b0, b1, c0, c1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_nmadd");
	a0 = ps_get_f32(state, frA, PS_LANE_0);
	a1 = ps_get_f32(state, frA, PS_LANE_1);
	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	c0 = ps_get_f32(state, frC, PS_LANE_0);
	c1 = ps_get_f32(state, frC, PS_LANE_1);
	d0 = -((a0 * c0) + b0);
	d1 = -((a1 * c1) + b1);
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_rsqrte(struct _ppcemu_state *state, uint frD, uint frB, uint Rc) {
	u32 hid2;
	float b0, b1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_rsqrte");

	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	d0 = 1.0 / sqrt(b0);
	d1 = 1.0 / sqrt(b1);
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}

void do_ps_res(struct _ppcemu_state *state, uint frD, uint frB, uint Rc) {
	u32 hid2;
	float b0, b1, d0, d1;

	PS_ENFORCE_CAP_IDX("ps_res");

	b0 = ps_get_f32(state, frB, PS_LANE_0);
	b1 = ps_get_f32(state, frB, PS_LANE_1);
	d0 = 1.0f / b0;
	d1 = 1.0f / b1;
	ps_set_f32(state, frD, PS_LANE_0, d0);
	ps_set_f32(state, frD, PS_LANE_1, d1);

	/* TODO: Update CR1 if Rc */
	(void)Rc;
}
