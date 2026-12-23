#ifndef t_aura_clock_h
#define t_aura_clock_h

/* The aura clocks of skills/s_timed_aura.c for tests: an aura's first check comes half a second after its carrier got
 * the ability and sees the frame completed then, and what it gave a unit lasts 4 s. A carrier whose rank a test writes
 * into ranks[] itself, with no ownership change reported, is checked at the first question instead. */
#include "../g_local.h"
#include "../skills/s_timed_aura.h"

static inline void auras_begin(void) { level.time += AURA_CHECK_MS + FRAMETIME, level.framenum++; }
static inline void auras_end(void) { level.time += AURA_HELP_MS, level.framenum++; }

#endif
