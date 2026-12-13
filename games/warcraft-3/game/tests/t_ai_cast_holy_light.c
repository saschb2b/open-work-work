#ifdef BZ_TESTS

/* When a computer's or a creep's Paladin spends Holy Light on a friend (#675). 1.29.2, measured with
 * tools/parity/probes/ai-cast-thresholds.j (a creep Paladin, Holy Light rank 3, 600 a heal): no light on a Footman of
 * its side stepped from 94% down to 29% (298 missing at most), nor on a 2000-life one at 80% (400 missing), in 40 s;
 * a light at once on the 2000-life one at 60% (800 missing). The friend has to miss the whole heal (DataA). Each test
 * puts the Paladin into a fight through the ordinary thinkers and runs simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define AHL(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AHL_LIGHT AHL('A', 'H', 'h', 'b')
#define AHL_FOE 1 // player slot; the human enemy the Paladin fights
#define AHL_MANA 500.0f // mana; the Paladin's pool
#define AHL_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks while a test runs
#define AHL_HEAL 210.0f // hit points; the fixture's Holy Light (DataA1), not the stock 200
#define AHL_FIGHT 64 // frames; 6.4 s, the probe's light came 0.8 s into the fight

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Holy Light as 1.29.2's AbilityData.slk has it at rank 1, except the cost and the heal. */
static char const ahl_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\n"
    "E\n";

static UnitWeapons_t const ahl_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ahl_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } ahlWorld_t;

static ahlWorld_t ahl_begin(void) {
    ahlWorld_t w = { parse_slk_string(ahl_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[AHL_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void ahl_end(ahlWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *ahl_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AHL_LIFE;
    unit->mana.value = unit->mana.max_value = AHL_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &ahl_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A creep Paladin at the origin fighting an armed enemy Footman, and an unarmed Footman of his camp 300 away with
 * `life` hit points of `max`. Returns the Footman of his camp; the Paladin in `paladin`. */
static edict_t *ahl_scene(edict_t **paladin, float life, float max) {
    edict_t *friend = ahl_unit(AHL('h', 'f', 'o', 'o'), 0, 300, PLAYER_NEUTRAL_AGGRESSIVE, false);
    *paladin = ahl_unit(AHL('H', 'p', 'a', 'l'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true);
    (*paladin)->data.UnitBalance = &ahl_stats;
    unit_learnability(*paladin, AHL_LIGHT);
    G_CreepGuardInit(*paladin);
    ahl_unit(AHL('h', 'f', 'o', 'o'), 90, 0, AHL_FOE, true);
    friend->health.max_value = max;
    friend->health.value = life;
    return friend;
}

/* Runs AHL_FIGHT frames or until the Paladin's mana drops: whether he cast. */
static bool ahl_cast(edict_t *paladin) {
    FOR_LOOP(i, AHL_FIGHT) {
        if (paladin->mana.value < AHL_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return paladin->mana.value < AHL_MANA - 0.5f;
}

/* 150 of 400 missing, more than a quarter of the friend's life but less than the heal: no light. */
TEST(wc3_ai_cast_holy_light, no_light_on_a_friend_missing_less_than_the_heal) {
    ahlWorld_t w = ahl_begin();
    edict_t *paladin, *friend = ahl_scene(&paladin, 250.0f, 400.0f);
    T_ASSERT(!ahl_cast(paladin));
    T_ASSERT(friend->health.value < 250.0f + AHL_HEAL / 2); /* its regeneration, no light */
    ahl_end(w);
}

/* 220 of 5000 missing, a scratch by the share but more than the heal: the light goes on it. */
TEST(wc3_ai_cast_holy_light, light_on_a_friend_missing_the_whole_heal) {
    ahlWorld_t w = ahl_begin();
    edict_t *paladin, *friend = ahl_scene(&paladin, AHL_LIFE - 220.0f, AHL_LIFE);
    T_ASSERT(ahl_cast(paladin));
    T_FEQ(friend->health.value, AHL_LIFE - 220.0f + AHL_HEAL, 5.0f);
    ahl_end(w);
}

#endif
