#ifdef BZ_TESTS

/* A creep or a computer's unit whose swing animation outlasts its weapon cooldown goes from swing to swing without
 * the "stand ready" move, and its cast turn lived only there: a creep Blademaster got one turn as his fight started
 * and never cast Wind Walk when his life came under a third mid-fight (#819). 1.29.2, measured with
 * tools/parity/probes/ai-cast-wind-walk.j: Wind Walk 0.3 s after his life came under a third, mid-fight, in each of
 * three scenes. Each test lets the fight run with chained swings, then changes a life and runs simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define SC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SC_WALK SC('A', 'O', 'w', 'k')
#define SC_LIGHT SC('A', 'H', 'h', 'b')
#define SC_FOE 1 // player slot; the human enemy the creeps fight
#define SC_MANA 500.0f // mana; every unit's pool
#define SC_LIFE 5000.0f // hit points; every unit's maximum: a 10-damage hit takes 0.2% of it
#define SC_COST 71.0f // mana; the fixture's Wind Walk, not the stock 75
#define SC_LIGHT_COST 67.0f // mana; the fixture's Holy Light, not the stock 65
#define SC_COOL 1.0f // s; the weapon cooldown, shorter than the swing animation
#define SC_SWING 1600 // ms; the attack animation, outlasting the cooldown as a level 10 Blademaster's does
#define SC_FIGHT 40 // frames; 4 s of chained swings before the life changes
#define SC_TURN 6 // frames; 0.6 s, two 300 ms cast turns
#define SC_BLOW 20 // frames; 2 s, in which the Footman strikes at least once: Wind Walk answers a blow
#define SC_HOLD 30 // frames; 3 s, as long as 1.29.2's Blademaster held at 34% without a Wind Walk

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Wind Walk and Holy Light as 1.29.2's AbilityData.slk has them at rank 1, except the costs. */
static char const sc_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"Rng1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K\"air,ground,enemy,neutral\"\n"
    "C;X4;K71\nC;X5;K5\nC;X6;K20\nC;X7;K20\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\nC;X12;K0\n"
    "C;X1;Y3;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K0\nC;X7;K0\nC;X8;K200\nC;X9;K0\nC;X10;K0\nC;X12;K800\n"
    "E\n";

static UnitWeapons_t const sc_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const sc_stats = { .strength = 20, .agility = 10, .intelligence = 15 };
/* The swing animation every unit's attack plays: longer than its cooldown, so the swings chain (attack_melee_cooldown
 * starts the next one at once). Test units have no model, so sc_run gives each swing this one. */
static animation_t const sc_swing = { .name = "attack", .interval = { 0, SC_SWING } };

typedef struct { slkTestData_t *rows, *old; } scWorld_t;

static scWorld_t sc_begin(void) {
    scWorld_t w = { parse_slk_string(sc_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[SC_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void sc_end(scWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground hero on the ordinary thinker with a melee attack, `code` learned. */
static edict_t *sc_hero(uint32_t class_id, float x, uint32_t player, uint32_t code) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = SC_LIFE;
    unit->mana.value = unit->mana.max_value = SC_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &sc_weapons;
    unit->data.UnitBalance = &sc_stats;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = SC_COOL, .damagePoint = 0.3f, .backswingPoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    if (code) unit_learnability(unit, code);
    if (player == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(unit);
    return unit;
}

static bool sc_swinging(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack && unit->currentmove->endfunc;
}

/* Runs `frames` frames, or until `caster`'s mana drops: whether it cast. A swing that started without an animation
 * gets sc_swing from its first frame; `swings` counts the swings `caster` started. */
static bool sc_run(edict_t *caster, uint32_t frames, uint32_t *swings) {
    FOR_LOOP(i, frames) {
        if (caster->mana.value < SC_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        FILTER_EDICTS(unit, unit->inuse && sc_swinging(unit) && unit->animation != &sc_swing) {
            if (unit == caster && swings) (*swings)++;
            unit->animation = &sc_swing;
            unit->s.frame = sc_swing.interval[0];
        }
    }
    return caster->mana.value < SC_MANA - 0.5f;
}

/* A creep Blademaster fighting an enemy Footman, his swings chained; at half his life he casts nothing. */
static edict_t *sc_blademaster(void) {
    edict_t *master = sc_hero(SC('O', 'b', 'l', 'a'), 0, PLAYER_NEUTRAL_AGGRESSIVE, SC_WALK);
    uint32_t swings = 0;
    sc_hero(SC('h', 'f', 'o', 'o'), 90, SC_FOE, 0);
    master->health.value = SC_LIFE * 0.5f;
    T_ASSERT(!sc_run(master, SC_FIGHT, &swings));
    T_ASSERT(swings >= 3); /* the swings came one after the other */
    T_ASSERT(sc_swinging(master));
    return master;
}

/* Under a third mid-fight he walks away in Wind Walk at the next blow, as 1.29.2's did after 0.3 s. */
TEST(wc3_ai_cast_swing_chain, wind_walk_under_a_third_mid_fight) {
    scWorld_t w = sc_begin();
    edict_t *master = sc_blademaster();
    master->health.value = SC_LIFE * 0.33f;
    T_ASSERT(sc_run(master, SC_BLOW, NULL));
    T_FEQ(master->mana.value, SC_MANA - SC_COST, 0.5f);
    T_NOT_NULL(unit_findstatus(master, SC('B', 'O', 'w', 'k')));
    sc_end(w);
}

/* At 34% mid-fight, held 3 s, still none: the new turns keep the measured line. */
TEST(wc3_ai_cast_swing_chain, no_wind_walk_at_34_percent_mid_fight) {
    scWorld_t w = sc_begin();
    edict_t *master = sc_blademaster();
    master->health.value = SC_LIFE * 0.34f;
    T_ASSERT(!sc_run(master, SC_HOLD, NULL));
    T_ASSERT(master->health.value > SC_LIFE / 3.0f);
    sc_end(w);
}

/* A creep Paladin, his swings chained, heals a fellow creep wounded mid-fight by more than Holy Light's amount. */
TEST(wc3_ai_cast_swing_chain, holy_light_on_a_friend_wounded_mid_fight) {
    scWorld_t w = sc_begin();
    edict_t *paladin = sc_hero(SC('H', 'p', 'a', 'l'), 0, PLAYER_NEUTRAL_AGGRESSIVE, SC_LIGHT);
    edict_t *friend = sc_hero(SC('O', 'b', 'l', 'a'), 0, PLAYER_NEUTRAL_AGGRESSIVE, 0);
    uint32_t swings = 0;
    friend->s.origin2.y = 60; gi.LinkEntity(friend);
    sc_hero(SC('h', 'f', 'o', 'o'), 90, SC_FOE, 0);
    T_ASSERT(!sc_run(paladin, SC_FIGHT, &swings));
    T_ASSERT(swings >= 3);
    friend->health.value = SC_LIFE - 400.0f;
    T_ASSERT(sc_run(paladin, SC_TURN, NULL));
    T_FEQ(paladin->mana.value, SC_MANA - SC_LIGHT_COST, 0.5f);
    T_FEQ(friend->health.value, SC_LIFE - 200.0f, 30.0f);
    sc_end(w);
}

#endif
