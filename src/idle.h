/*
 * libppcemu - Internal Headers - Idle loop detection
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_INTERNAL_IDLE_H
#define _LIBPPCEMU_INTERNAL_IDLE_H

#include <stdbool.h>
#include "state.h"
#include "types.h"

/* longest loop considered, in instructions */
#define IDLE_MAX_LEN 8

struct idle_loop {
	bool checking;
	u32 start, end; /* addresses of the first and last instruction */
	uint len; /* instructions run so far this iteration */
	/* state at the start of the iteration */
	u32 gpr[32];
	u32 cr, xer;
	/* don't check the loop ending at 'backoff_pc' for this many iterations */
	u32 backoff_pc;
	uint backoff;
};

/* the branch at 'end' just went to the current PC: start checking that loop */
void ppcemu_idle_begin(const struct _ppcemu_state *state, struct idle_loop *loop, u32 end);

/*
 * Whether the instruction, about to run, can only change the PC, GPRs, CR and XER,
 * and gets anything it loads from the data cache.
 */
bool ppcemu_idle_safe(const struct _ppcemu_state *state, u32 inst);

/* whether an iteration left the state as it found it */
bool ppcemu_idle_unchanged(const struct _ppcemu_state *state, const struct idle_loop *loop);

static __inline__ void ppcemu_idle_reject(struct idle_loop *loop, uint backoff) {
	loop->checking = false;
	loop->backoff_pc = loop->end;
	loop->backoff = backoff;
}

#endif /* _LIBPPCEMU_INTERNAL_IDLE_H */
