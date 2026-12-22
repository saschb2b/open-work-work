#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* A unit that reincarnates does not die for triggers in 1.29.2: EVENT_UNIT_DEATH and EVENT_PLAYER_UNIT_DEATH stay
 * silent while Reincarnation (or a carried Ankh) brings it back, and fire as usual for a death it does not come back
 * from. Maps rely on it: BattleShips counts a death and makes the ship invulnerable from its death trigger. Its widget's
 * event (TriggerRegisterDeathEvent) comes for every death (tools/parity/probes/widget-death-rebirth.j). */

#define BZ_AORE MAKEFOURCC('A', 'O', 'r', 'e') // rawcode; Tauren Chieftain Reincarnation

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Non-stock cells: a 5 second delay (stock 7) and a 100 second cooldown (stock 240). */
static char const rd_slk[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Cool1\"\n"
    "C;Y2;X1;K\"AOre\"\nC;Y2;X2;K\"AOre\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"5\"\nC;Y2;X5;K\"100\"\nE\n";

/* How many death events of each kind the unit has queued since the queue was last cleared. */
static uint32_t rd_deaths(edict_t const *unit, EVENTTYPE type) {
    uint32_t count = 0;
    for (uint32_t i = level.events.read; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == unit) count++;
    return count;
}

static void rd_clear(void) { G_FreeEventQueue(); memset(level.events.handlers, 0, sizeof(level.events.handlers)); }

/* The thinker that brings the unit back, run by the per-entity scheduler at the given time. */
static void rd_run(uint32_t time) {
    level.time = time;
    FILTER_EDICTS(e, e->inuse && e->think == reincarnation_think) G_RunEntity(e);
}

TEST(wc3_reincarnation, a_unit_that_comes_back_does_not_die_for_triggers) {
    slkTestData_t *rows, *old;
    edict_t *unit, *enemy;
    reset_entities(); setup_test_world(); level.time = 1000;
    rows = parse_slk_string(rd_slk); old = G_SetSLKRows("AbilityData", rows);
    unit = alloc_test_unit(MAKEFOURCC('n','c','e','n'), 0, 0);
    enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 64, 0);
    unit->s.player = 0; enemy->s.player = 1;
    unit->svflags |= SVF_MONSTER; enemy->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 400;
    unit->unit_state->ranks[0] = MAKE(heroability_t, .code = BZ_AORE, .level = 1);
    unit->die = unit_die;

    rd_clear();
    T_Damage(unit, enemy, 100000);
    T_ASSERT(M_IsDead(unit));
    T_EQ(rd_deaths(unit, EVENT_UNIT_DEATH), 0u);
    T_EQ(rd_deaths(unit, EVENT_PLAYER_UNIT_DEATH), 0u);
    T_EQ(rd_deaths(unit, EVENT_WIDGET_DEATH), 1u);
    rd_run(level.time + 4900);
    T_ASSERT(M_IsDead(unit));
    rd_run(level.time + 100);
    T_ASSERT(!M_IsDead(unit));

    /* With Reincarnation cooling down the next death is final, and triggers hear it. */
    rd_clear();
    T_Damage(unit, enemy, 100000);
    T_ASSERT(M_IsDead(unit));
    T_EQ(rd_deaths(unit, EVENT_UNIT_DEATH), 1u);
    T_EQ(rd_deaths(unit, EVENT_PLAYER_UNIT_DEATH), 1u);
    T_EQ(rd_deaths(unit, EVENT_WIDGET_DEATH), 1u);
    rd_run(level.time + 60000);
    T_ASSERT(M_IsDead(unit));
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
