#ifdef BZ_TESTS

/* At what share of his life a computer's or a creep's Blademaster casts Wind Walk (#678). 1.29.2, measured with
 * tools/parity/probes/ai-cast-wind-walk.j (a creep Blademaster, Wind Walk rank 3, his life set lower in steps while
 * he fights Footmen that outlast the scene): Wind Walk at 33.1%, 33.2% and 33.1% of his life, against one Footman and
 * against three, 0.3 s after his life came under a third; none while it stood at 33.5% for 2 s or at 34% for 3 s.
 * Each test puts the Blademaster into a fight through the ordinary thinkers and runs simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define AWW(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AWW_WALK AWW('A', 'O', 'w', 'k')
#define AWW_FOE 1 // player slot; the human enemy the Blademaster fights
#define AWW_MANA 500.0f // mana; every unit's pool
#define AWW_LIFE 5000.0f // hit points; every unit's maximum: a 10-damage hit takes 0.2% of it
#define AWW_COST 71.0f // mana; the fixture's Wind Walk, not the stock 75
#define AWW_HOLD 30 // frames; 3 s, as long as 1.29.2's Blademaster held at 34% without a Wind Walk

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Wind Walk as 1.29.2's AbilityData.slk has it at rank 1, except the cost. */
static char const aww_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K\"air,ground,enemy,neutral\"\n"
    "C;X4;K71\nC;X5;K5\nC;X6;K20\nC;X7;K20\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\n"
    "E\n";

static UnitWeapons_t const aww_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const aww_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } awwWorld_t;

static awwWorld_t aww_begin(void) {
    awwWorld_t w = { parse_slk_string(aww_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[AWW_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void aww_end(awwWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *aww_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AWW_LIFE;
    unit->mana.value = unit->mana.max_value = AWW_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &aww_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A creep Blademaster at the origin with Wind Walk, fighting an armed enemy Footman, at `share` of his life. */
static edict_t *aww_scene(float share) {
    edict_t *master = aww_unit(AWW('O', 'b', 'l', 'a'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true);
    master->data.UnitBalance = &aww_stats;
    unit_learnability(master, AWW_WALK);
    G_CreepGuardInit(master);
    aww_unit(AWW('h', 'f', 'o', 'o'), 90, 0, AWW_FOE, true);
    master->health.value = AWW_LIFE * share;
    return master;
}

/* Runs AWW_HOLD frames or until the Blademaster's mana drops: whether he cast. */
static bool aww_cast(edict_t *master) {
    FOR_LOOP(i, AWW_HOLD) {
        if (master->mana.value < AWW_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return master->mana.value < AWW_MANA - 0.5f;
}

/* At 34% of his life, held for 3 s of the fight, no Wind Walk. */
TEST(wc3_ai_cast_wind_walk, no_wind_walk_at_34_percent) {
    awwWorld_t w = aww_begin();
    edict_t *master = aww_scene(0.34f);
    T_ASSERT(!aww_cast(master));
    T_ASSERT(master->health.value > AWW_LIFE / 3.0f); /* the Footman's hits kept him above a third */
    aww_end(w);
}

/* Under a third, at 33%, he walks away in it at once. */
TEST(wc3_ai_cast_wind_walk, wind_walk_under_a_third) {
    awwWorld_t w = aww_begin();
    edict_t *master = aww_scene(0.33f);
    T_ASSERT(aww_cast(master));
    T_FEQ(master->mana.value, AWW_MANA - AWW_COST, 0.5f);
    T_NOT_NULL(unit_findstatus(master, AWW('B', 'O', 'w', 'k')));
    aww_end(w);
}

#endif
