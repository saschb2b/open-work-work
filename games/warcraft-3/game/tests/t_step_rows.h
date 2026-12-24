#ifndef t_step_rows_h
#define t_step_rows_h
#ifdef BZ_TESTS

#include "t_utils.h"

#define STEP_ROWS_RANGE 90.0f // world units; a Footman's and a Peasant's reach, so the step from one is 190

/* What a computer's step back from a hit asks of both types (docs/games/warcraft-3/ai-unit-flee.md): they walk, strike hand to
 * hand and run when they are hit, and a Hero has attributes. The fixture archive's rows say none of it. */
static inline void step_rows(edict_t *unit, bool hero) {
    static UnitData_t const data = { .canFlee = true };
    static UnitBalance_t const plain = { .speed = 270 }, attributes = { .speed = 270, .strength = 20 };
    unit->data.UnitData = &data;
    unit->data.UnitBalance = hero ? &attributes : &plain;
    unit->targtype = TARG_GROUND;
    unit->unit_state->attack1.type = ATK_NORMAL;
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    unit->unit_state->attack1.range = STEP_ROWS_RANGE;
}

#endif /* BZ_TESTS */
#endif /* t_step_rows_h */
