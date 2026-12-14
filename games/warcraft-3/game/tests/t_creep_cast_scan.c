#ifdef BZ_TESTS

/* A creep caster in a fight casts its autocast spell on the 3 s scan counted from its creation, whatever its ranged
 * attack is doing then (#1247). 1.29.2, tools/parity/probes/creep-ai-cast.j and creep-ai-cast-2.j: Kobold Geomancers
 * and Satyr Shadowdancers made at 0 to 1.1 s, fighting a Footman that came 0.2 to 2 s after them, all ordered Slow or
 * Curse 3.02 s after they were made, and at 6.02 s when the Footman came after 3 s. The engine cast 0.2 to 0.7 s
 * later. */

#include "test.h"
#include "../skills/s_skills.h"

#define CRS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CRS_SLOW CRS('A', 's', 'l', 'o')
#define CRS_BSLO CRS('B', 's', 'l', 'o')
#define CRS_LIFE 5000.0f // hit points; nothing dies while a test runs
#define CRS_GAP 350.0f // world units; the Footman's start east of the caster, inside both Slow's and the missile's range
#define CRS_RUN 80 // frames; 8 s, past the second scan
#define CRS_REHIT 40 // frames; 4 s after the cast, two of the caster's 1.8 s weapon cooldowns

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Slow as 1.29.2's AbilityData.slk has it. */
static char const crs_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K\"air,ground,enemy\"\n"
    "C;X4;K50\nC;X5;K1\nC;X6;K700\nC;X7;K0.6\nC;X8;K0.25\nC;X9;K60\nC;X10;K10\nC;X11;K\"Bslo\"\n"
    "E\n";

static UnitAbilities_t const crs_caster = { .abilList = "Aslo" };
static UnitWeapons_t const crs_weapons = { .attacksEnabled = 1 };

typedef struct { slkTestData_t *rows, *old; } crsWorld_t;

static crsWorld_t crs_begin(void) {
    crsWorld_t w = { parse_slk_string(crs_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void crs_end(crsWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

static void crs_run(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

/* A live ground unit on the ordinary thinker: the caster with the Geomancer's missile (1.8 s cooldown, 0.38 s damage
 * point, 0.6 s backswing), or the Footman that walks up to it and hits back. */
static edict_t *crs_unit(float x, uint32_t player, bool caster) {
    edict_t *unit = alloc_test_unit(CRS('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->spawn_time = level.time;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = CRS_LIFE;
    unit->mana.value = unit->mana.max_value = 300;
    unit->runtime.acquisition_range = 500.0f;
    unit->data.UnitWeapons = &crs_weapons;
    if (caster) unit->data.UnitAbilities = &crs_caster;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = caster ? ATK_MAGIC : ATK_NORMAL, .weapon = caster ? WPN_MISSILE : WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = caster ? 1.8f : 1.35f, .damagePoint = caster ? 0.38f : 0.5f, .backswingPoint = caster ? 0.6f : 0.5f, .range = caster ? 600.0f : 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 900.0f });
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The caster's age in ms when its Footman, made `foe_at` ms after it, was slowed; 0 for never. The fight goes on
 * after the cast: the caster acquires the Footman afresh and hits it again. */
static uint32_t crs_slow_age(uint32_t foe_at) {
    crsWorld_t w = crs_begin();
    edict_t *creep = crs_unit(0, PLAYER_NEUTRAL_AGGRESSIVE, true), *foe = NULL;
    uint32_t const made = level.time;
    uint32_t age = 0;
    float life;

    G_CreepGuardInit(creep);
    T_ASSERT(G_SetUnitAutocast(creep, CRS_SLOW, true));
    FOR_LOOP(i, CRS_RUN) {
        if (!foe && level.time - made >= foe_at) foe = crs_unit(CRS_GAP, 0, false);
        crs_run();
        if (foe && G_UnitStatusLevel(foe, CRS_BSLO)) { age = level.time - made; break; }
    }
    life = foe ? foe->health.value : 0.0f;
    FOR_LOOP(i, CRS_REHIT) crs_run();
    T_ASSERT(foe && foe->health.value < life);
    crs_end(w);
    return age;
}

/* Foes arriving at 1.0, 1.3, 1.7 and 2.3 s meet the caster's shots at different points, the windup among them; each
 * is slowed on the first scan, at 3 s (retail 3.02 s). */
TEST(wc3_creep_cast_scan, slow_comes_on_the_first_scan_whatever_the_swing) {
    static uint32_t const arrive[] = { 1000, 1300, 1700, 2300 };
    FOR_LOOP(i, sizeof(arrive) / sizeof(*arrive)) {
        T_EQ(crs_slow_age(arrive[i]), AUTOCAST_SCAN_PERIOD);
    }
}

/* A foe made after the first scan waits for the second, at 6 s (retail 6.02 s for foes made at 3.6 and 5.2 s); that
 * scan falls in the caster's windup, which used to put the Slow off to 6.4 s. */
TEST(wc3_creep_cast_scan, a_later_foe_waits_for_the_next_scan) {
    T_EQ(crs_slow_age(3600), 2 * AUTOCAST_SCAN_PERIOD);
}

/* A creep is made issuing its autocast's on order and its guard orders (#982); none of them moves its scan off its
 * creation, so its first period ends 3 s after it was made, not 3.1 s. */
TEST(wc3_creep_cast_scan, the_orders_a_creep_is_made_with_leave_its_scan_on_creation) {
    edict_t *creep;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    creep = unit_create(PLAYER_NEUTRAL_AGGRESSIVE, BZ_WC3_UNIT_PEASANT, &MAKE(vec2_t, 256.0f, 256.0f), 0);
    T_NOT_NULL(creep);
    if (!creep) return;
    T_ASSERT(creep->orders->creep_guard_enabled);
    T_EQ(creep->spawn_time, 1000);
    T_EQ(creep->unit_state->autocast_scan, 0);
    G_TryUnitIdleAutocast(creep);
    T_EQ(creep->unit_state->autocast_scan, 1000 + AUTOCAST_SCAN_PERIOD);
}

#endif
