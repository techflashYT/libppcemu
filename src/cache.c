/*
 * libppcemu - Memory caching
 *
 * Copyright (C) 2026 Techflash
 */

#include "state.h"
#define LOG_LEVEL cache_loglevel

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ppcemu/endian.h>
#include <ppcemu/snoop.h>
#include "cache.h"
#include "decode.h"
#include "log.h"
#include "mem.h"
#include "types.h"

/*
 * Utility funcs
 */
static int cache_is_power_of_two(size_t x) {
	return x != 0 && (x & (x - 1)) == 0;
}

static u32 cache_line_base(u32 addr) {
	return addr & ~(u32)CACHE_LINE_MASK;
}

static uint cache_line_offset(u32 addr) {
	return (uint)(addr & CACHE_LINE_MASK);
}

static uint cache_index_for_line(const struct cache *c, u32 line_base) {
	return (uint)((line_base >> 5) & (u32)(c->line_count - 1));
}

static struct cacheline *cache_lookup_slot(struct cache *c, u32 line_base) {
	return &c->lines[cache_index_for_line(c, line_base)];
}

/*
 * Bus helpers
 */
static void bus_write_line(struct _ppcemu_state *state, u32 phys, void *data) {
	state->bus_hook((struct ppcemu_state *)state, phys, CACHE_LINE_SIZE, data, true);
}

static void bus_read_line(struct _ppcemu_state *state, u32 phys, void *data) {
	state->bus_hook((struct ppcemu_state *)state, phys, CACHE_LINE_SIZE, data, false);
}

static void bus_access_bypass(struct _ppcemu_state *state, u32 phys, uint size, void *data, bool write) {
	state->bus_hook((struct ppcemu_state *)state, phys, size, data, write);
}


/* Initialize a cache */
static int cache_init(struct cache *c, uint cache_size, bool is_data_cache) {
	uint line_count;
	struct cacheline *lines;

	assert(c);
	assert(cache_size);
	assert(!(cache_size % CACHE_LINE_SIZE));
	line_count = cache_size / CACHE_LINE_SIZE;
	assert(cache_is_power_of_two(line_count));

	lines = malloc(line_count * sizeof(struct cacheline));
	if (!lines)
		return -1;
	memset(lines, 0, line_count * sizeof(struct cacheline));

	/* no need to clear, filling a line initializes its block */
	if (!is_data_cache) {
		c->decoded = malloc(line_count * CACHE_LINE_WORDS * sizeof(struct decoded_insn));
		if (!c->decoded) {
			free(lines);
			return -1;
		}
	}

	c->lines = lines;
	c->line_count = line_count;
	c->is_data_cache = is_data_cache;
	return 0;
}

static void cache_destroy(struct cache *c) {
	if (!c) return;
	free(c->lines);
	free(c->decoded);
	c->lines = NULL;
	c->decoded = NULL;
	c->line_count = 0;
	c->is_data_cache = 0;
}

int ppcemu_cache_init(struct _ppcemu_state *state, uint icache_size, uint dcache_size) {
	memset(&state->icache, 0, sizeof(struct cache));
	memset(&state->dcache, 0, sizeof(struct cache));

	if (cache_init(&state->icache, icache_size, false))
		return -1;

	if (cache_init(&state->dcache, dcache_size, true)) {
		cache_destroy(&state->icache);
		return -1;
	}

	state->icache.ppcemu_state = state;
	state->dcache.ppcemu_state = state;

	return 0;
}

void ppcemu_cache_destroy(struct _ppcemu_state *state) {
	cache_destroy(&state->icache);
	cache_destroy(&state->dcache);
}

/* Internal cacheline management */
static void cache_writeback_slot_if_needed(struct cache *c, struct cacheline *line) {
	if (!c->is_data_cache) return;
	if (!line->valid || !line->dirty) return;
	bus_write_line(c->ppcemu_state, line->tag, line->data);
	line->dirty = 0;
}

static struct cacheline *cache_get_line(struct cache *c, u64 line_base) {
	struct cacheline *line = cache_lookup_slot(c, line_base);

	if (line->valid && line->tag == line_base)
		return line; /* hit */

	if (line->valid && line->locked)
		return NULL; /* set is pinned by a locked line: caller must bypass */

	/* miss: evict old line if needed */
	if (line->valid)
		cache_writeback_slot_if_needed(c, line);

	/* fill new line */
	bus_read_line(c->ppcemu_state, line_base, line->data);
	line->tag = line_base;
	line->valid = 1;
	line->dirty = 0;
	line->locked = 0;

	return line;
}

/* I$ operations */
struct cacheline *ppcemu_icache_fill(struct cache *icache, u32 addr) {
	struct cacheline *line;
	struct decoded_insn *block;
	uint i;

	assume(icache);
	assume(!icache->is_data_cache);

	/* the line being replaced may be the one the fetch shortcut points at */
	ppcemu_ifetch_invalidate_line(icache->ppcemu_state);

	line = cache_get_line(icache, cache_line_base(addr));
	assume(line); /* I$ lines are never locked */

	/* the only place where I$ data changes, so also the only one to drop decoded instructions */
	block = ppcemu_icache_block(icache, line);
	for (i = 0; i < CACHE_LINE_WORDS; i++) {
		block[i].handler = ppcemu_decode_cached;
		block[i].inst = ppcemu_be32_to_cpu(((u32 *)line->data)[i]);
	}

	return line;
}

void ppcemu_icache_invalidate_line(struct cache *icache, u32 addr) {
	u32 line_base;
	struct cacheline *line;

	verbose("icache inval: 0x%08x\r\n", addr);

	assert(icache != NULL);
	assert(!icache->is_data_cache);

	line_base = cache_line_base(addr);
	line = cache_lookup_slot(icache, line_base);

	if (line->valid && line->tag == line_base) {
		line->valid = 0;
		line->dirty = 0;
		ppcemu_ifetch_invalidate_line(icache->ppcemu_state);
	}
}

/* D$ operations */
void ppcemu_dcache_load(struct cache *dcache, u32 addr, uint size, void *out) {
	u32 line_base;
	uint offset, n1, n2;
	struct cacheline *line, *line2;

	assume(dcache);
	assume(dcache->is_data_cache);
	assume(size == 1 || size == 2 || size == 4 || size == 8);

	line_base = cache_line_base(addr);
	offset = cache_line_offset(addr);

	if (offset + size <= CACHE_LINE_SIZE) {
		line = cache_get_line(dcache, line_base);
		if (line)
			memcpy(out, &line->data[offset], size);
		else
			bus_access_bypass(dcache->ppcemu_state, addr, size, out, false);
	} else {
		/* Crosses a 32-byte boundary: split into two accesses */
		n1 = CACHE_LINE_SIZE - offset;
		n2 = size - n1;

		line = cache_get_line(dcache, line_base);
		line2 = cache_get_line(dcache, line_base + CACHE_LINE_SIZE);

		if (line)
			memcpy(out, &line->data[offset], n1);
		else
			bus_access_bypass(dcache->ppcemu_state, addr, n1, out, false);

		if (line2)
			memcpy(((u8 *)out) + n1, &line2->data[0], n2);
		else
			bus_access_bypass(dcache->ppcemu_state, line_base + CACHE_LINE_SIZE, n2, ((u8 *)out) + n1, false);
	}
}

void ppcemu_dcache_store(struct cache *dcache, u32 addr, unsigned size, void *in) {
	u32 line_base;
	uint offset, n1, n2;
	struct cacheline *line, *line2;

	assume(dcache);
	assume(dcache->is_data_cache);
	assume(size == 1 || size == 2 || size == 4 || size == 8);

	line_base = cache_line_base(addr);
	offset = cache_line_offset(addr);

	if (offset + size <= CACHE_LINE_SIZE) {
		line = cache_get_line(dcache, line_base);
		if (line) {
			memcpy(&line->data[offset], in, size);
			line->dirty = 1;
		}
		else
			bus_access_bypass(dcache->ppcemu_state, addr, size, in, true);
	} else {
		/* Crosses a 32-byte boundary: split into two stores */
		n1 = CACHE_LINE_SIZE - offset;
		n2 = size - n1;

		line = cache_get_line(dcache, line_base);
		line2 = cache_get_line(dcache, line_base + CACHE_LINE_SIZE);

		if (line) {
			memcpy(&line->data[offset], in, n1);
			line->dirty = 1;
		}
		else
			bus_access_bypass(dcache->ppcemu_state, addr, n1, in, true);

		if (line2) {
			memcpy(&line2->data[0], ((u8 *)in) + n1, n2);
			line2->dirty = 1;
		}
		else
			bus_access_bypass(dcache->ppcemu_state, line_base + CACHE_LINE_SIZE, n2, ((u8 *)in) + n1, true);
	}
}

void ppcemu_dcache_zero_line(struct cache *dcache, u32 addr) {
	u32 line_base;
	struct cacheline *line;
	u8 zero_line[CACHE_LINE_SIZE] = {0};

	assert(dcache);
	assert(dcache->is_data_cache);

	line_base = cache_line_base(addr);
	line = cache_lookup_slot(dcache, line_base);

	if (line->valid && line->locked && line->tag != line_base) {
		/* set is pinned by a locked line: zero the block on the bus instead */
		bus_write_line(dcache->ppcemu_state, line_base, zero_line);
		return;
	}

	if (!(line->valid && line->tag == line_base)) {
		if (line->valid)
			cache_writeback_slot_if_needed(dcache, line);

		line->tag = line_base;
		line->valid = 1;
	}

	memset(line->data, 0, CACHE_LINE_SIZE);
	line->dirty = 1;
}

/* for dcbz_l */
void ppcemu_dcache_zero_line_locked(struct cache *dcache, u32 addr) {
	u32 line_base;
	struct cacheline *line;

	assert(dcache);
	assert(dcache->is_data_cache);

	line_base = cache_line_base(addr);
	line = cache_lookup_slot(dcache, line_base);

	if (line->valid && line->locked && line->tag != line_base) {
		/* the set already holds a different locked line: nothing we can do */
		warn("dcbz_l: 0x%08x: set already locked by line 0x%08x, ignoring\r\n", addr, line->tag);
		return;
	}

	if (!(line->valid && line->tag == line_base)) {
		if (line->valid)
			cache_writeback_slot_if_needed(dcache, line);

		line->tag = line_base;
		line->valid = 1;
	}

	memset(line->data, 0, CACHE_LINE_SIZE);
	line->dirty = 1;
	line->locked = 1;
}

void ppcemu_dcache_writeback_line(struct cache *dcache, u32 addr) {
	u32 line_base;
	struct cacheline *line;

	verbose("dcache wb: 0x%08x\r\n", addr);

	assert(dcache);
	assert(dcache->is_data_cache);

	line_base = cache_line_base(addr);
	line = cache_lookup_slot(dcache, line_base);

	if (line->valid && line->tag == line_base && line->dirty) {
		bus_write_line(dcache->ppcemu_state, line->tag, line->data);
		line->dirty = 0;
	}
}

void ppcemu_dcache_invalidate_line(struct cache *dcache, u32 addr) {
	u32 line_base;
	struct cacheline *line;

	verbose("dcache inval: 0x%08x\r\n", addr);

	assert(dcache);
	assert(dcache->is_data_cache);

	line_base = cache_line_base(addr);
	line = cache_lookup_slot(dcache, line_base);

	if (line->valid && line->tag == line_base) {
		/* plain invalidate: discard without writeback */
		line->valid = 0;
		line->dirty = 0;
		line->locked = 0;
	}
}

void ppcemu_dcache_writeback_invalidate_line(struct cache *dcache, u32 addr) {
	u32 line_base;
	struct cacheline *line;

	verbose("dcache wb+inval: 0x%08x\r\n", addr);

	assert(dcache);
	assert(dcache->is_data_cache);

	line_base = cache_line_base(addr);
	line = cache_lookup_slot(dcache, line_base);

	if (line->valid && line->tag == line_base) {
		if (line->dirty)
			bus_write_line(dcache->ppcemu_state, line->tag, line->data);

		line->valid = 0;
		line->dirty = 0;
		line->locked = 0;
	}
}

void ppcemu_dcache_writeback_all(struct cache *dcache) {
	uint i;
	struct cacheline *line;

	assert(dcache);
	assert(dcache->is_data_cache);

	for (i = 0; i < dcache->line_count; i++) {
		line = &dcache->lines[i];

		if (line->dirty)
			bus_write_line(dcache->ppcemu_state, line->tag, line->data);

		line->dirty = 0;
	}
}

void ppcemu_cache_invalidate_all(struct cache *cache) {
	uint i;
	struct cacheline *line;

	assert(cache);

	for (i = 0; i < cache->line_count; ++i) {
		line = &cache->lines[i];
		line->valid = 0;
		line->dirty = 0;
		line->locked = 0;
	}

	if (!cache->is_data_cache)
		ppcemu_ifetch_invalidate_line(cache->ppcemu_state);
}

uint ppcemu_dcache_snoop(struct cache *dcache, uint op, u32 addr, u32 size) {
	u32 line_base, last;
	struct cacheline *line;
	uint pushed = 0;

	assert(dcache);
	assert(dcache->is_data_cache);

	if (!size)
		return 0;

	line_base = cache_line_base(addr);
	last = cache_line_base(addr + size - 1);

	for (;;) {
		line = cache_lookup_slot(dcache, line_base);

		if (line->valid && line->tag == line_base && !line->locked) {
			verbose("dcache snoop %u: 0x%08x%s\r\n", op, line_base, line->dirty ? " (dirty)" : "");
			if (op != PPCEMU_SNOOP_KILL && line->dirty) {
				bus_write_line(dcache->ppcemu_state, line->tag, line->data);
				pushed++;
			}
			line->valid = 0;
			line->dirty = 0;
		}

		if (line_base == last)
			break;

		line_base += CACHE_LINE_SIZE;
	}

	return pushed;
}

uint ppcemu_snoop(struct ppcemu_state *emu, enum ppcemu_snoop_op op, u32 phys, u32 size) {
	struct _ppcemu_state *state = (struct _ppcemu_state *)emu;

	/* bus snooping only works in RUN and DOZE */
	if (state->power_state == PPCEMU_POWER_STATE_NAP || state->power_state == PPCEMU_POWER_STATE_SLEEP)
		return 0;

	return ppcemu_dcache_snoop(&state->dcache, op, phys, size);
}
