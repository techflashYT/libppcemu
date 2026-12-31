/*
 * libppcemu - PowerPC Instruction handling - Load/Store
 *
 * Copyright (C) 2026 Techflash
 */

#define LOG_LEVEL loadstore_loglevel
#include <stdio.h>
#include <ppcemu/endian.h>
#include "../exception.h"
#include "../log.h"
#include "../mem.h"
#include "../state.h"

#ifdef DEBUG_LOADSTORE
#define mem_debug debug
#else
static void mem_debug(const char *fmt, ...) {
	(void)fmt;
}
#endif

u32 __attribute__((noinline)) do_basic_store_slow(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 d, enum virt2phys_err *err_out) {
	u32 b, ea, v32;
	u16 v16;
	u8 v8;
	enum virt2phys_err err;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	ea = b + (i32)(i16)d;
	mem_debug("basic store: len=%u, rS=%u, rS(val)=0x%08x, rA=%u, b=0x%08x, d=%d, ea=0x%08x\r\n", len, rS, state->gpr[rS], rA, b, (i32)(i16)d, ea);

	switch (len) {
	case 1: {
		v8 = (u8)state->gpr[rS];
		err = _do_basic_store(state, len, ea, &v8);
		break;
	}
	case 2: {
		v16 = ppcemu_cpu_to_be16((u16)state->gpr[rS]);
		err = _do_basic_store(state, len, ea, &v16);
		break;
	}
	case 4: {
		v32 = ppcemu_cpu_to_be32(state->gpr[rS]);
		err = _do_basic_store(state, len, ea, &v32);
		break;
	}
	default: {
		assert(!"Unreachable");
		err = V2P_SUCCESS;
		break;
	}
	}

	if (err_out)
		*err_out = err;

	return ea;
}

u32 __attribute__((noinline)) do_indexed_store_slow(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 rB, enum virt2phys_err *err_out) {
	u32 b, ea, v32;
	u16 v16;
	u8 v8;
	enum virt2phys_err err;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	ea = b + (i32)state->gpr[rB];
	mem_debug("indexed store: len=%u, rS=%u, rS(val)=0x%08x, rA=%u, rB=%u, rB(val)=%d, b=0x%08x, ea=0x%08x\r\n", len, rS, state->gpr[rS], rA, rB, state->gpr[rB], b, ea);

	switch (len) {
	case 1: {
		v8 = (u8)state->gpr[rS];
		err = _do_basic_store(state, len, ea, &v8);
		break;
	}
	case 2: {
		v16 = ppcemu_cpu_to_be16((u16)state->gpr[rS]);
		err = _do_basic_store(state, len, ea, &v16);
		break;
	}
	case 4: {
		v32 = ppcemu_cpu_to_be32(state->gpr[rS]);
		err = _do_basic_store(state, len, ea, &v32);
		break;
	}
	default: {
		assert(!"Unreachable");
		err = V2P_SUCCESS;
		break;
	}
	}

	if (err_out)
		*err_out = err;

	return ea;
}

u32 do_indexed_store_brev(struct _ppcemu_state *state, uint len, uint rS, uint rA, u16 rB) {
	u32 b, ea, v32;
	u16 v16;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	ea = b + (i32)state->gpr[rB];
	mem_debug("indexed store brev: len=%u, rS=%u, rS(val)=0x%08x, rA=%u, rB=%u, rB(val)=%d, b=0x%08x, ea=0x%08x\r\n", len, rS, state->gpr[rS], rA, rB, state->gpr[rB], b, ea);

	switch (len) {
	case 2: {
		v16 = ppcemu_cpu_to_le16((u16)state->gpr[rS]);
		_do_basic_store(state, len, ea, &v16);
		break;
	}
	case 4: {
		v32 = ppcemu_cpu_to_le32(state->gpr[rS]);
		_do_basic_store(state, len, ea, &v32);
		break;
	}
	default: {
		assert(!"Unreachable");
		break;
	}
	}

	return ea;
}

void do_stmw(struct _ppcemu_state *state, uint rS, uint rA, u16 d) {
	u32 ea, b, val;
	int r;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	ea = b + (i32)(i16)d;

	/* alignment exception */
	if ((ea & 3) || (state->msr & PPCEMU_MSR_LE)) {
		state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DSISR)] = (1u << 14) | (7u << 10) | (rS << 5) | rA;
		state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DAR)] = ea;
		exception_fire(state, EXCEPTION_ALIGN);
		return;
	}

	for (r = rS; r <= 31; r++) {
		val = ppcemu_cpu_to_be32(state->gpr[r]);
		if (_do_basic_store(state, 4, ea, &val) != V2P_SUCCESS)
			return;
		ea += 4;
	}
}

enum virt2phys_err __attribute__((noinline)) do_basic_load_slow(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint d, u32 *ea_out) {
	u32 b, ea, v32;
	u8 v8;
	u16 v16;
	enum virt2phys_err v2p_err;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	ea = b + (i32)(i16)d;
	if (ea_out)
		*ea_out = ea;

	switch (len) {
	case 1: {
		v2p_err = _do_basic_load(state, len, ea, &v8);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = (u32)v8;
		break;
	}
	case 2: {
		v2p_err = _do_basic_load(state, len, ea, &v16);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = (u32)ppcemu_be16_to_cpu(v16);
		break;
	}
	case 4: {
		v2p_err = _do_basic_load(state, len, ea, &v32);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = ppcemu_be32_to_cpu(v32);
		break;
	}
	default: {
		assert(!"Unreachable");
		break;
	}
	}
	mem_debug("basic load: len=%u, rD=%u, rA=%u, b=0x%08x, d=%d, ea=0x%08x, result=0x%08x\r\n", len, rD, rA, b, (i32)(i16)d, ea, state->gpr[rD]);

	return v2p_err;
}

enum virt2phys_err __attribute__((noinline)) do_indexed_load_slow(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB, u32 *ea_out) {
	u32 b, ea, v32, rBval;
	u8 v8;
	u16 v16;
	enum virt2phys_err v2p_err;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	rBval = state->gpr[rB];
	ea = b + (i32)rBval;
	if (ea_out)
		*ea_out = ea;

	switch (len) {
	case 1: {
		v2p_err = _do_basic_load(state, len, ea, &v8);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = (u32)v8;
		break;
	}
	case 2: {
		v2p_err = _do_basic_load(state, len, ea, &v16);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = (u32)ppcemu_be16_to_cpu(v16);
		break;
	}
	case 4: {
		v2p_err = _do_basic_load(state, len, ea, &v32);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = ppcemu_be32_to_cpu(v32);
		break;
	}
	default: {
		assert(!"Unreachable");
		break;
	}
	}
	mem_debug("indexed load: len=%u, rD=%u, rA=%u, rB=%u, rB(val)=%d, b=0x%08x, ea=0x%08x, result=0x%08x\r\n", len, rD, rA, rB, (i32)rBval, b, ea, state->gpr[rD]);

	return v2p_err;
}

enum virt2phys_err do_indexed_load_brev(struct _ppcemu_state *state, uint len, uint rD, uint rA, uint rB, u32 *ea_out) {
	u32 b, ea, v32;
	u16 v16;
	enum virt2phys_err v2p_err;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	ea = b + (i32)state->gpr[rB];
	if (ea_out)
		*ea_out = ea;

	switch (len) {
	case 2: {
		v2p_err = _do_basic_load(state, len, ea, &v16);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = (u32)ppcemu_le16_to_cpu(v16);
		break;
	}
	case 4: {
		v2p_err = _do_basic_load(state, len, ea, &v32);
		if (v2p_err != V2P_SUCCESS)
			return v2p_err;
		state->gpr[rD] = ppcemu_le32_to_cpu(v32);
		break;
	}
	default: {
		assert(!"Unreachable");
		break;
	}
	}
	mem_debug("indexed load brev: len=%u, rD=%u, rA=%u, rB=%u, b=0x%08x, ea=0x%08x, result=0x%08x\r\n", len, rD, rA, rB, b, ea, state->gpr[rD]);

	return v2p_err;
}

void do_lmw(struct _ppcemu_state *state, uint rD, uint rA, u16 d) {
	u32 ea, b, val;
	int r;

	if (rA == 0)
		b = 0;
	else
		b = state->gpr[rA];

	ea = b + (i32)(i16)d;

	/* alignment exception */
	if ((ea & 3) || (state->msr & PPCEMU_MSR_LE)) {
		state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DSISR)] = (7u << 10) | (rD << 5) | rA;
		state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DAR)] = ea;
		exception_fire(state, EXCEPTION_ALIGN);
		return;
	}

	for (r = rD; r <= 31; r++) {
		if (_do_basic_load(state, 4, ea, &val) != V2P_SUCCESS)
			return;
		state->gpr[r] = ppcemu_be32_to_cpu(val);
		ea += 4;
	}
}


/*
 * Raise an alignment exception for a string op attempted with MSR[LE] set
 */
static void string_align_exception(struct _ppcemu_state *state, uint xo, uint rD, uint rA, u32 ea) {
	u32 dsisr;

	dsisr = ((xo & 0x3u) << 15) | (((xo >> 5) & 1u) << 14) | (((xo >> 6) & 0xfu) << 10) | (rD << 5) | rA;
	state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DSISR)] = dsisr;
	state->sprs[ppcemu_sprn_to_idx(PPCEMU_SPRN_DAR)] = ea;
	exception_fire(state, EXCEPTION_ALIGN);
}

void do_stswi(struct _ppcemu_state *state, uint rS, uint rA, uint NB) {
	u32 ea;
	uint r, i, n;
	u8 val;

	if (rA == 0)
		ea = 0;
	else
		ea = state->gpr[rA];

	if (state->msr & PPCEMU_MSR_LE) {
		string_align_exception(state, 725, rS, rA, ea);
		return;
	}

	if (NB == 0)
		n = 32;
	else
		n = NB;

	r = rS - 1;
	i = 0;
	do {
		if (i == 0)
			r = (r + 1) % 32;

		val = (u8)((state->gpr[r] >> (24 - i)) & 0xff);
		if (_do_basic_store(state, 1, ea, &val) != V2P_SUCCESS)
			return;
		i += 8;

		if (i == 32)
			i = 0;

		ea++;
		n--;
	} while (n > 0);
}

void do_lswi(struct _ppcemu_state *state, uint rD, uint rA, uint NB) {
	u32 ea;
	uint r, i, n, nr;
	u8 val;

	if (rA == 0)
		ea = 0;
	else
		ea = state->gpr[rA];

	if (NB == 0)
		n = 32;
	else
		n = NB;

	/* invalid form: rA (or r0, when rA == 0) is in the range of registers to be loaded */
	nr = (n + 3) / 4;
	if (((rA - rD) & 31u) < nr) {
		exception_fire(state, EXCEPTION_PROGRAM);
		return;
	}

	if (state->msr & PPCEMU_MSR_LE) {
		string_align_exception(state, 597, rD, rA, ea);
		return;
	}

	r = rD - 1;
	i = 0;
	do {
		if (i == 0) {
			r = (r + 1) % 32;
			state->gpr[r] = 0;
		}

		if (_do_basic_load(state, 1, ea, &val) != V2P_SUCCESS)
			return;
		state->gpr[r] |= ((u32)val) << (24 - i);
		i += 8;

		if (i == 32)
			i = 0;

		ea++;
		n--;
	} while (n > 0);
}
