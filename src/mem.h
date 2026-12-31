/*
 * libppcemu - Internal Headers - Memory handling
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_INTERNAL_MEM_H
#define _LIBPPCEMU_INTERNAL_MEM_H

#include <ppcemu/endian.h>
#include <ppcemu/msr.h>
#include <stddef.h>
#include "state.h"
#include "types.h"

enum virt2phys_err {
	V2P_SUCCESS,
	V2P_NOT_MAPPED,
	V2P_NO_PERMS,
	V2P_DIRECT_STORE
};

/* converts a virtual address to a physical one, returning various values if it failed */
enum virt2phys_err ppcemu_virt2phys_slow(struct _ppcemu_state *state, u32 virt, u32 *phys, bool *cacheable, bool ifetch, bool write);

/* fast path: translation on and a micro-TLB hit; everything else goes to the slow path */
static __inline__ enum virt2phys_err ppcemu_virt2phys(struct _ppcemu_state *state, u32 virt, u32 *phys, bool *cacheable, bool ifetch, bool write) {
	if (state->msr & (ifetch ? PPCEMU_MSR_IR : PPCEMU_MSR_DR)) {
		if (tlb_lookup(ifetch ? &state->itlb : &state->dtlb, virt >> 12, (state->msr & PPCEMU_MSR_PR) != 0, write, virt, phys, cacheable))
			return V2P_SUCCESS;
	}

	return ppcemu_virt2phys_slow(state, virt, phys, cacheable, ifetch, write);
}

const char *v2p_strerror(enum virt2phys_err err);
void ppcemu_set_dsi_info(struct _ppcemu_state *state, u32 ea, enum virt2phys_err err, bool write);
void ppcemu_set_isi_info(struct _ppcemu_state *state, enum virt2phys_err err);
enum virt2phys_err _do_basic_store_nohook(struct _ppcemu_state *state, uint len, u32 ea, void *val);
enum virt2phys_err _do_basic_load_nohook(struct _ppcemu_state *state, uint len, u32 ea, void *val);

static __inline__ enum virt2phys_err _do_basic_load(struct _ppcemu_state *state, uint len, u32 ea, void *val) {
	u32 phys;
	bool cacheable;
	struct cacheline *line;
	uint off;

	if (state->loadstore_hook)
		state->loadstore_hook((struct ppcemu_state *)state, ea, len, val, false);

	if ((state->msr & PPCEMU_MSR_DR) &&
	    tlb_lookup(&state->dtlb, ea >> 12, (state->msr & PPCEMU_MSR_PR) != 0, false, ea, &phys, &cacheable) && cacheable) {
		line = &state->dcache.lines[(phys >> 5) & (state->dcache.line_count - 1)];
		off = phys & CACHE_LINE_MASK;

		if (line->valid && line->tag == (phys & ~CACHE_LINE_MASK) && off + len <= CACHE_LINE_SIZE) {
			switch (len) {
			/* FIXME: these are faster on my Mac, but are they actually portable? */
			case 1: __builtin_memcpy(val, &line->data[off], 1); return V2P_SUCCESS;
			case 2: __builtin_memcpy(val, &line->data[off], 2); return V2P_SUCCESS;
			case 4: __builtin_memcpy(val, &line->data[off], 4); return V2P_SUCCESS;
			case 8: __builtin_memcpy(val, &line->data[off], 8); return V2P_SUCCESS;
			default: break;
			}
		}
	}

	return _do_basic_load_nohook(state, len, ea, val);
}

static __inline__ enum virt2phys_err _do_basic_store(struct _ppcemu_state *state, uint len, u32 ea, void *val) {
	u32 phys;
	bool cacheable;
	struct cacheline *line;
	uint off;

	if (state->loadstore_hook)
		state->loadstore_hook((struct ppcemu_state *)state, ea, len, val, true);

	if ((state->msr & PPCEMU_MSR_DR) &&
	    tlb_lookup(&state->dtlb, ea >> 12, (state->msr & PPCEMU_MSR_PR) != 0, true, ea, &phys, &cacheable) && cacheable) {
		line = &state->dcache.lines[(phys >> 5) & (state->dcache.line_count - 1)];
		off = phys & CACHE_LINE_MASK;

		if (line->valid && line->tag == (phys & ~CACHE_LINE_MASK) && off + len <= CACHE_LINE_SIZE) {
			switch (len) {
			/* FIXME: these are faster on my Mac, but are they actually portable? */
			case 1: __builtin_memcpy(&line->data[off], val, 1); line->dirty = 1; return V2P_SUCCESS;
			case 2: __builtin_memcpy(&line->data[off], val, 2); line->dirty = 1; return V2P_SUCCESS;
			case 4: __builtin_memcpy(&line->data[off], val, 4); line->dirty = 1; return V2P_SUCCESS;
			case 8: __builtin_memcpy(&line->data[off], val, 8); line->dirty = 1; return V2P_SUCCESS;
			default: break;
			}
		}
	}

	return _do_basic_store_nohook(state, len, ea, val);
}

/*
 * The D$ bytes which an access goes straight to, or NULL if anything else needs
 * doing.  Lets the common load or store run without a call or a stack buffer.
 */
static __inline__ __attribute__((always_inline)) u8 *ppcemu_dcache_hit(struct _ppcemu_state *state, uint len, u32 ea, bool write) {
	u32 phys;
	bool cacheable;
	struct cacheline *line;
	uint off;

	if (state->loadstore_hook || !(state->msr & PPCEMU_MSR_DR) ||
	    !tlb_lookup(&state->dtlb, ea >> 12, (state->msr & PPCEMU_MSR_PR) != 0, write, ea, &phys, &cacheable) || !cacheable)
		return NULL;

	line = &state->dcache.lines[(phys >> 5) & (state->dcache.line_count - 1)];
	off = phys & CACHE_LINE_MASK;
	if (!line->valid || line->tag != (phys & ~CACHE_LINE_MASK) || off + len > CACHE_LINE_SIZE)
		return NULL;

	if (write)
		line->dirty = 1;

	return &line->data[off];
}

/* a big-endian load of 1, 2 or 4 bytes, zero-extended, if it hits the D$ */
static __inline__ __attribute__((always_inline)) bool ppcemu_load_hit(struct _ppcemu_state *state, uint len, u32 ea, u32 *val) {
	const u8 *data = ppcemu_dcache_hit(state, len, ea, false);
	u32 v32;
	u16 v16;

	if (unlikely(!data))
		return false;

	if (len == 1)
		*val = data[0];
	else if (len == 2) {
		__builtin_memcpy(&v16, data, 2);
		*val = ppcemu_be16_to_cpu(v16);
	}
	else {
		__builtin_memcpy(&v32, data, 4);
		*val = ppcemu_be32_to_cpu(v32);
	}

	return true;
}

/* likewise for a store of the low 'len' bytes of 'val' */
static __inline__ __attribute__((always_inline)) bool ppcemu_store_hit(struct _ppcemu_state *state, uint len, u32 ea, u32 val) {
	u8 *data = ppcemu_dcache_hit(state, len, ea, true);
	u32 v32;
	u16 v16;

	if (unlikely(!data))
		return false;

	if (len == 1)
		data[0] = (u8)val;
	else if (len == 2) {
		v16 = ppcemu_cpu_to_be16((u16)val);
		__builtin_memcpy(data, &v16, 2);
	}
	else {
		v32 = ppcemu_cpu_to_be32(val);
		__builtin_memcpy(data, &v32, 4);
	}

	return true;
}

/* MSR bits which change how a fetch is translated, packed below the block offset */
#define IFETCH_KEY(msr) ((((msr) & PPCEMU_MSR_IR) ? 1u : 0u) | (((msr) & PPCEMU_MSR_PR) ? 2u : 0u))
/* no address + IFETCH_KEY() ever has these low bits */
#define IFETCH_TAG_NONE 0xffffffffu

/* the I$ contents changed */
static __inline__ void ppcemu_ifetch_invalidate_line(struct _ppcemu_state *state) {
	state->ifetch_tag = IFETCH_TAG_NONE;
}

/* address translation or cacheability may have changed */
static __inline__ void ppcemu_ifetch_invalidate(struct _ppcemu_state *state) {
	ppcemu_ifetch_invalidate_line(state);
	state->ifetch_page_tag = IFETCH_TAG_NONE;
}

void ppcemu_tlb_flush_all(struct _ppcemu_state *state);
void ppcemu_tlb_flush_segment(struct _ppcemu_state *state, uint sreg);
void ppcemu_tlb_flush_page(struct _ppcemu_state *state, u32 virt);

#endif /* _LIBPPCEMU_INTERNAL_MEM_H */
