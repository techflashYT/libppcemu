/*
 * libppcemu - Internal Headers - Memory caching
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_INTERNAL_CACHE_H
#define _LIBPPCEMU_INTERNAL_CACHE_H

#include "types.h"

#define CACHE_LINE_SIZE 32u
#define CACHE_LINE_MASK (CACHE_LINE_SIZE - 1u)
#define CACHE_LINE_WORDS (CACHE_LINE_SIZE / 4u)

struct _ppcemu_state;
typedef void (*ppcemu_insn_handler)(struct _ppcemu_state *state, u32 inst);

/* one I$ word, ready to dispatch */
struct decoded_insn {
	ppcemu_insn_handler handler;
	u32 inst; /* host endian */
};

struct cacheline {
	u32 tag; /* full aligned line base address */
	u8 valid;
	u8 dirty; /* only meaningful for D$ */
	u8 locked; /* only meaningful for D$: exempt from eviction */
	u8 _pad[5];
	u8 data[CACHE_LINE_SIZE];
};

struct cache {
	struct _ppcemu_state *ppcemu_state; /* pointer back to top-level state */
	struct cacheline *lines;
	struct decoded_insn *decoded; /* only for I$: CACHE_LINE_WORDS per line */
	uint line_count;   /* must be power of two */
	int is_data_cache;
};

/* the slot an address would occupy, without checking or filling it */
static __inline__ struct cacheline *ppcemu_icache_line(struct cache *c, u32 addr) {
	return &c->lines[(addr >> 5) & (c->line_count - 1)];
}

/* the decoded instructions belonging to an I$ line */
static __inline__ struct decoded_insn *ppcemu_icache_block(struct cache *c, const struct cacheline *line) {
	return &c->decoded[(line - c->lines) * CACHE_LINE_WORDS];
}

extern int ppcemu_cache_init(struct _ppcemu_state *state, uint icache_size, uint dcache_size);
extern void ppcemu_cache_destroy(struct _ppcemu_state *state);
extern struct cacheline *ppcemu_icache_fill(struct cache *icache, u32 phys);
extern void ppcemu_icache_invalidate_line(struct cache *icache, u32 phys);
extern void ppcemu_dcache_load(struct cache *dcache, u32 phys, uint size, void *out);
extern void ppcemu_dcache_store(struct cache *dcache, u32 phys, unsigned size, void *in);
extern void ppcemu_dcache_zero_line(struct cache *dcache, u32 phys);
extern void ppcemu_dcache_zero_line_locked(struct cache *dcache, u32 phys);
extern void ppcemu_dcache_writeback_line(struct cache *dcache, u32 phys);
extern void ppcemu_dcache_invalidate_line(struct cache *dcache, u32 phys);
extern void ppcemu_dcache_writeback_invalidate_line(struct cache *dcache, u32 phys);
extern void ppcemu_dcache_writeback_all(struct cache *dcache);
extern void ppcemu_cache_invalidate_all(struct cache *cache);
extern uint ppcemu_dcache_snoop(struct cache *dcache, uint op, u32 phys, u32 size);

#endif /* _LIBPPCEMU_INTERNAL_CACHE_H */
