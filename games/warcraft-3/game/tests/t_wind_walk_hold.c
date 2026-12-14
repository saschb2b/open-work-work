#ifdef BZ_TESTS

/* A Blademaster under Wind Walk leaves the enemies beside him alone (#875). 1.29.2, measured with
 * tools/parity/probes/wind-walk-acquire.j and ai-cast-wind-walk-after.j: a player's Blademaster ordered to cast it in
 * the middle of an attack has no order afterwards and lands no hit for the 16 s left; one that casts it idle leaves a
 * creep Footman that appears 150 from him alone for 18 s; a creep Blademaster that casts it under a third of his life
 * mid-fight stands invisible for the 33 s left, hits nothing and casts nothing more. The engine took the attack up
 * again, broke the Wind Walk at the first hit and, for the creep, cast it again each 5 s cooldown. */

#include "test.h"
#include "../skills/s_skills.h"

#define WH(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define WH_WALK WH('A', 'O', 'w', 'k')
#define WH_BUFF WH('B', 'O', 'w', 'k')
#define WH_FOE 1 // player slot; the human enemy of every Blademaster
#define WH_MANA 500.0f // mana; every unit's pool
#define WH_LIFE 5000.0f // hit points; every unit's maximum
#define WH_COST 71.0f // mana; the fixture's Wind Walk, not the stock 75
#define WH_FIGHT 30 // frames; 3 s, two swings of the 1.5 s weapon
#define WH_HOLD 60 // frames; 6 s, longer than Wind Walk's 5 s cooldown

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Wind Walk as 1.29.2's AbilityData.slk has it at rank 1, except the cost. */
static char const wh_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K\"air,ground,enemy,neutral\"\n"
    "C;X4;K71\nC;X5;K5\nC;X6;K20\nC;X7;K20\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\n"
    "E\n";

static UnitWeapons_t const wh_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const wh_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } whWorld_t;

static whWorld_t wh_begin(void) {
    whWorld_t w = { parse_slk_string(wh_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[WH_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void wh_end(whWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker with a melee attack; a hero with Wind Walk when `walk`. */
static edict_t *wh_unit(uint32_t class_id, float x, uint32_t player, bool walk) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = WH_LIFE;
    unit->mana.value = unit->mana.max_value = WH_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &wh_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    if (walk) unit->data.UnitBalance = &wh_stats, unit_learnability(unit, WH_WALK);
    if (player == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(unit);
    return unit;
}

static void wh_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool wh_attacks(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* A player's Blademaster ordered to cast Wind Walk while he attacks stands under it, and his enemy loses no more life. */
TEST(wc3_wind_walk_hold, ordered_in_an_attack_he_stops_attacking) {
    whWorld_t w = wh_begin();
    edict_t *master = wh_unit(WH('O', 'b', 'l', 'a'), 0, 0, true);
    edict_t *foe = wh_unit(WH('h', 'f', 'o', 'o'), 90, WH_FOE, false);
    float life;
    foe->runtime.acquisition_range = 0.0f; /* the Footman only stands */
    T_ASSERT(G_IssueTargetOrderById(master, G_OrderId("attack"), foe));
    wh_run(WH_FIGHT);
    T_ASSERT(foe->health.value < WH_LIFE);
    T_ASSERT(G_IssueImmediateOrderById(master, G_OrderId("windwalk")));
    T_FEQ(master->mana.value, WH_MANA - WH_COST, 0.5f);
    life = foe->health.value;
    wh_run(WH_HOLD);
    T_ASSERT(!wh_attacks(master));
    T_ASSERT(foe->health.value >= life - 0.01f); /* it lost nothing; it regenerates */
    T_NOT_NULL(unit_findstatus(master, WH_BUFF));
    wh_end(w);
}

/* Idle under Wind Walk he leaves an enemy that comes within reach alone; once it ends, he attacks it. */
TEST(wc3_wind_walk_hold, idle_under_it_he_acquires_no_enemy) {
    whWorld_t w = wh_begin();
    edict_t *master = wh_unit(WH('O', 'b', 'l', 'a'), 0, 0, true), *foe;
    T_ASSERT(G_IssueImmediateOrderById(master, G_OrderId("windwalk")));
    foe = wh_unit(WH('h', 'f', 'o', 'o'), 150, WH_FOE, false);
    foe->runtime.acquisition_range = 0.0f;
    wh_run(WH_HOLD);
    T_ASSERT(!wh_attacks(master));
    T_FEQ(foe->health.value, WH_LIFE, 0.01f);
    unit_removestatus(master, unit_findstatus(master, WH_BUFF), STATUS_REMOVE_SCRIPT);
    /* Wind Walk ended inside its order, so its hold outlasts the buff until an ordinary order (#1521,
     * t_instant_cast_acquire.c): 1.29.2's Blademaster, its BOwk removed by script 5 s after the cast, attacked
     * nothing in the 14 s after (build/retail/tsc5.j). A stop then lets him acquire. */
    wh_run(WH_FIGHT);
    T_ASSERT(!wh_attacks(master));
    T_ASSERT(G_IssueImmediateOrderById(master, G_OrderId("stop")));
    wh_run(WH_FIGHT);
    T_ASSERT(wh_attacks(master) && master->goalentity == foe);
    wh_end(w);
}

/* A creep Blademaster that casts it under a third of his life mid-fight stands under it and casts it once. */
TEST(wc3_wind_walk_hold, a_creep_casts_it_once_and_stands) {
    whWorld_t w = wh_begin();
    edict_t *master = wh_unit(WH('O', 'b', 'l', 'a'), 0, PLAYER_NEUTRAL_AGGRESSIVE, true);
    edict_t *foe = wh_unit(WH('h', 'f', 'o', 'o'), 90, WH_FOE, false);
    float life;
    master->health.value = WH_LIFE * 0.5f;
    wh_run(WH_FIGHT);
    T_ASSERT(wh_attacks(master) && foe->health.value < WH_LIFE);
    master->health.value = WH_LIFE * 0.3f;
    wh_run(WH_FIGHT);
    T_FEQ(master->mana.value, WH_MANA - WH_COST, 0.5f);
    life = foe->health.value;
    FOR_LOOP(i, WH_HOLD) master->health.value = WH_LIFE * 0.3f, wh_run(1);
    T_FEQ(master->mana.value, WH_MANA - WH_COST, 0.5f); /* no second cast */
    T_ASSERT(!wh_attacks(master));
    T_NOT_NULL(unit_findstatus(master, WH_BUFF));
    T_ASSERT(foe->health.value >= life - 0.01f);
    wh_end(w);
}

#endif
