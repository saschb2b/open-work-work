#ifdef BZ_TESTS

/* Nobody attacks a unit Sleep holds unless ordered to (issue #1384). Retail 1.29.2 (build/retail/sleep.j, sleep3.j):
 * a level 10 Dreadlord slept a Neutral Hostile Footman 250 away, and neither it nor a Footman of its own touched the
 * sleeper for the 13 s logged, long after the 2 s invulnerable grace: an idle one never acquired it, and one already
 * attacking it, ordered or acquired, dropped its attack when the Sleep landed and never came back. The engine's units
 * kept their attacks through the grace and acquired the sleeper after it, waking it with their blows. */

#include "test.h"
#include "../skills/s_skills.h"

#define SNA_X 512.0f // world x; the caster's place, well inside the test world
#define SNA_Y 512.0f // world y; every unit's row
#define SNA_FAR 250.0f // world units; caster to sleeper, as in the probe, inside the 600 acquisition range
#define SNA_LIFE 1000.0f // hit points; every unit's
#define SNA_FRAMES 60u // frames; 6 s, three times the grace, many acquisition scans

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Sleep as 1.29.2's AUsl rank 1: 15 s on units, 4 s on heroes, a 2 s invulnerable grace (DataA). */
static char const sna_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AUsl\"\nC;X2;K\"AUsl\"\nC;X3;K\"air,ground,enemy,organic,neutral\"\nC;X4;K800\nC;X5;K15\n"
    "C;X6;K4\nC;X7;K2\nC;X8;K\"BUsl,BUsp,Bust\"\n"
    "E\n";
static UnitAbilities_t const sna_spells = { .abilList = "AUsl" };
static UnitWeapons_t const sna_weapons = { .attacksEnabled = 1 };

static edict_t *sna_unit(uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->die = unit_die; ent->think = monster_think; ent->movetype = MOVETYPE_STEP;
    ent->unitinfo.MoveSpeed = 270.0f; ent->collision = 16.0f; ent->runtime.acquisition_range = 600.0f;
    ent->health.value = ent->health.max_value = SNA_LIFE;
    ent->data.UnitWeapons = &sna_weapons;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 90, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(ent); /* acquisition finds units through the area grid */
    unit_stand(ent);
    return ent;
}

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *ally, *enemy; } snaFix_t;

/* The caster with Sleep and an idle armed ally of player 0, and an armed enemy of player 1 SNA_FAR away. */
static void sna_begin(snaFix_t *fix, uint32_t foe) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    fix->rows = parse_slk_string(sna_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->caster = sna_unit(0, SNA_X, SNA_Y), fix->ally = sna_unit(0, SNA_X - 100, SNA_Y + 150);
    fix->enemy = sna_unit(foe, SNA_X + SNA_FAR, SNA_Y);
    if (foe == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(fix->enemy);
    fix->caster->data.UnitAbilities = &sna_spells;
}

static void sna_end(snaFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

static void sna_run(void) {
    FOR_LOOP(i, SNA_FRAMES) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* The control: awake, the enemy is acquired and hurt within the same 6 s. */
TEST(wc3_sleep_not_acquired, idle_units_acquire_an_awake_enemy) {
    snaFix_t fix;
    sna_begin(&fix, 1);
    sna_run();
    T_ASSERT(fix.enemy->health.value < SNA_LIFE);
    sna_end(&fix);
}

/* The caster and an idle ally stand beside a slept enemy for 6 s: neither acquires it, and it sleeps on unhurt. */
static void sna_sleeper(uint32_t foe) {
    snaFix_t fix;
    sna_begin(&fix, foe);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("AUsl"), fix.enemy));
    T_ASSERT(unit_hasstatusstate(fix.enemy, WC3_STATUS_STATE_SLEEPING));
    sna_run();
    T_FEQ(fix.enemy->health.value, SNA_LIFE, .001f);
    T_ASSERT(unit_hasstatusstate(fix.enemy, WC3_STATUS_STATE_SLEEPING));
    T_ASSERT(fix.caster->goalentity != fix.enemy && fix.ally->goalentity != fix.enemy);
    sna_end(&fix);
}

TEST(wc3_sleep_not_acquired, idle_units_leave_a_sleeper_alone) { sna_sleeper(1); }

/* An ally already attacking the enemy, by its own acquisition or by an Attack order, drops the attack when the Sleep
 * lands and leaves the sleeper alone. */
static void sna_attacking(bool ordered) {
    snaFix_t fix;
    sna_begin(&fix, 1);
    T_ASSERT(ordered ? S_OrderAttack(fix.ally, fix.enemy) : (order_attack(fix.ally, fix.enemy), true));
    T_ASSERT(fix.ally->goalentity == fix.enemy);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("AUsl"), fix.enemy));
    T_ASSERT(fix.ally->goalentity != fix.enemy);
    sna_run();
    T_FEQ(fix.enemy->health.value, SNA_LIFE, .001f);
    T_ASSERT(unit_hasstatusstate(fix.enemy, WC3_STATUS_STATE_SLEEPING));
    sna_end(&fix);
}

TEST(wc3_sleep_not_acquired, an_acquired_attack_drops_the_sleeper) { sna_attacking(false); }
TEST(wc3_sleep_not_acquired, an_ordered_attack_drops_the_sleeper) { sna_attacking(true); }

/* The inverse: an Attack ordered on the sleeper is carried out once the grace is over, and the blow wakes it. */
TEST(wc3_sleep_not_acquired, an_attack_ordered_on_a_sleeper_wakes_it) {
    snaFix_t fix;
    sna_begin(&fix, 1);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("AUsl"), fix.enemy));
    T_ASSERT(S_OrderAttack(fix.ally, fix.enemy));
    sna_run();
    T_ASSERT(fix.enemy->health.value < SNA_LIFE);
    T_ASSERT(!unit_hasstatusstate(fix.enemy, WC3_STATUS_STATE_SLEEPING));
    sna_end(&fix);
}

/* The probe's sleeper: a Neutral Hostile Footman guarding its camp. */
TEST(wc3_sleep_not_acquired, idle_units_leave_a_sleeping_creep_alone) { sna_sleeper(PLAYER_NEUTRAL_AGGRESSIVE); }

#endif
