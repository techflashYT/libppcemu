/*
 * libppcemu - Running
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_RUN_H
#define _LIBPPCEMU_RUN_H

#include <ppcemu/state.h>
#include <stdint.h>

/*
 * Run one instruction of emulation.
 *
 * Will trigger any relevant hooks as needed.
 *
 * Parameters:
 * - 'emu': ppcemu instance to step
 */
extern void ppcemu_step(struct ppcemu_state *emu);

enum ppcemu_run_result {
	/* 'max_steps' steps were used up */
	PPCEMU_RUN_BUDGET,
	/* nothing inside the CPU can ever change its state, only the host can */
	PPCEMU_RUN_STUCK,
	/* ppcemu_stop() was called */
	PPCEMU_RUN_STOPPED
};

/*
 * Run many instructions, skipping over idle time where nothing observable would
 * happen: low-power states, and short loops which only poll the data cache.
 *
 * The CPU ends up as it would after that many calls of ppcemu_step(), given the
 * same outside events.
 *
 * Parameters:
 * - 'emu': ppcemu instance to run
 * - 'max_steps': number of steps to run, or 0 for no limit.  When stuck with a
 *   limit, all of it is still used up (so time passes); without one, this
 *   returns at once.
 * - 'executed': if not NULL, set to the number of steps which were run
 * - 'skipped': if not NULL, set to the number of steps which were only
 *   accounted for.  'executed' + 'skipped' is the total number of steps.
 */
extern enum ppcemu_run_result ppcemu_run(struct ppcemu_state *emu, uint64_t max_steps,
					 uint64_t *executed, uint64_t *skipped);

/*
 * Make ppcemu_run() return.  May be called from a hook, or from another thread.
 * If ppcemu_run() isn't running, the next call returns immediately.
 */
extern void ppcemu_stop(struct ppcemu_state *emu);

#endif /* _LIBPPCEMU_RUN_H */
