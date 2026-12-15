#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* Monster Lure (AImo) as measured in 1.29.2 (docs/games/warcraft-3/neutral-creep-guard.md#monster-lure): the ward
 * first pulls DataB + DataC seconds after it is placed (7 in the stock row), then every DataC seconds until it
 * expires; a creep that comes into Area later is drawn at the next pull; a camp asleep at night wakes and comes;
 * DataA places that many wards. Before (issue #598) the ward pulled once, at DataB, and left sleepers asleep, and
 * DataA and DataC were not read. The fixture archive has no nlur, so the ward is hfoo. */

#define MLR_AIMO MAKEFOURCC('A', 'I', 'm', 'o') // Monster Lure
#define MLR_BIMO MAKEFOURCC('B', 'I', 'm', 'o') // the ward's Monster Lure buff
#define MLR_X -900.0f // world units; the ward's place, leaving 1924 units of the test world to its east
#define MLR_STOCK_FIRST 7000u // milliseconds; stock DataB1=5 plus DataC1=2, measured: the first pull
#define MLR_STOCK_EVERY 2000u // milliseconds; stock DataC1=2, measured: the time between pulls
#define MLR_STOCK_LIFE 60000u // milliseconds; stock Dur1=60
#define MLR_ODD_FIRST 5000u // milliseconds; the non-stock row's DataB1=2 plus DataC1=3

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void G_RunEntities(void);

#define MLR_SLK(dur, area, a, b, c) \
    "ID;PWXL;N;EBB;Y2;X13\n" \
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\n" \
    "C;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"Area1\"\n" \
    "C;Y1;X10;K\"DataA1\"\nC;Y1;X11;K\"DataB1\"\nC;Y1;X12;K\"DataC1\"\nC;Y1;X13;K\"UnitID1\"\n" \
    "C;Y1;X14;K\"BuffID1\"\n" \
    "C;Y2;X1;K\"AImo\"\nC;Y2;X2;K\"AImo\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"_\"\n" \
    "C;Y2;X5;K\"75\"\nC;Y2;X6;K\"0\"\nC;Y2;X7;K\"500\"\nC;Y2;X8;K\"" dur "\"\nC;Y2;X9;K\"" area "\"\n" \
    "C;Y2;X10;K\"" a "\"\nC;Y2;X11;K\"" b "\"\nC;Y2;X12;K\"" c "\"\n" \
    "C;Y2;X13;K\"hfoo\"\nC;Y2;X14;K\"BImo\"\nE\n"

/* The stock row, and one whose every cell differs from it so no stock constant passes. */
static char const mlr_stock[] = MLR_SLK("60", "1750", "1", "5", "2");
static char const mlr_odd[] = MLR_SLK("30", "900", "3", "2", "3");

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster, *lure;
    float hour;
} mlrFix_t;

static edict_t *mlr_unit(float x, uint32_t owner) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 0);
    ent->s.player = owner; ent->svflags |= SVF_MONSTER; ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand; ent->die = unit_die; ent->think = monster_think; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 500;
    ent->mana.value = ent->mana.max_value = 500;
    ent->unitinfo.MoveSpeed = 300;
    ent->unit_state->attack1.type = ATK_NORMAL; ent->unit_state->attack1.range = 30;
    ent->unit_state->attack1.cooldown = 1; ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_WARD;
    ent->runtime.acquisition_range = 200; /* the "Camp" value every melee map sets */
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* A guarding creep whose camp is `distance` east of the ward; `sleeps` gives it natural sleep, as camps have. */
static edict_t *mlr_creep(float distance, bool sleeps) {
    edict_t *creep = mlr_unit(MLR_X + distance, PLAYER_NEUTRAL_AGGRESSIVE);
    if (sleeps) ((sleep_t *)G_AddSleep(creep))->can_sleep = true;
    G_CreepGuardInit(creep);
    ai_stand(creep);
    return creep;
}

static void mlr_setup(mlrFix_t *fix, char const *slk) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->hour = G_GetTimeOfDay();
    fix->rows = parse_slk_string(slk); fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->caster = mlr_unit(MLR_X - 100.0f, 0);
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MLR_AIMO, .level = 1);
    fix->lure = NULL;
}

/* Cast through the real point-spell path; the ward is the first unit it summoned, given stock nlur's HP and
 * targType (the fixture's hfoo row has neither). Returns how many wards the cast placed. */
static uint32_t mlr_cast(mlrFix_t *fix) {
    vec2_t const point = { MLR_X, 0 };
    uint32_t wards = 0;
    T_ASSERT(S_CastPointTargetSpell(fix->caster, MLR_AIMO, &point));
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == MLR_AIMO) {
        if (!fix->lure) fix->lure = ent;
        ent->health.value = ent->health.max_value = 200;
        ent->targtype = TARG_WARD;
        wards += G_UnitStatusLevel(ent, MLR_BIMO) == 1;
    }
    return wards;
}

static void mlr_done(mlrFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    G_SetTimeOfDay(fix->hour); G_UpdateTimeOfDay();
    reset_entities(); setup_test_world();
}

/* Game frames until `ms` after the cast, so the ward's timed life and its pulls run as in play. */
static void mlr_until(uint32_t ms) {
    while (level.time < 1000 + ms) level.time += FRAMETIME, G_RunEntities();
}

static bool mlr_drawn(edict_t const *lure, edict_t const *creep) {
    return creep->goalentity == lure && creep->currentmove && creep->currentmove->proc == CAbilityAttack &&
        !G_UnitIsSleeping(creep);
}

/* The first pull is DataB + DataC after the ward is placed: 7 seconds in the stock row, 5 in the other. */
TEST(wc3_monster_lure_repeat, first_pull_is_an_interval_after_the_delay) {
    mlrFix_t fix; edict_t *creep;
    mlr_setup(&fix, mlr_stock);
    creep = mlr_creep(1100, false);
    mlr_cast(&fix);
    T_NOT_NULL(fix.lure);
    mlr_until(MLR_STOCK_FIRST - FRAMETIME);
    T_ASSERT(!mlr_drawn(fix.lure, creep));
    mlr_until(MLR_STOCK_FIRST);
    T_ASSERT(mlr_drawn(fix.lure, creep));
    mlr_done(&fix);

    mlr_setup(&fix, mlr_odd);
    creep = mlr_creep(800, false);
    mlr_cast(&fix);
    T_NOT_NULL(fix.lure);
    mlr_until(MLR_ODD_FIRST - FRAMETIME);
    T_ASSERT(!mlr_drawn(fix.lure, creep));
    mlr_until(MLR_ODD_FIRST);
    T_ASSERT(mlr_drawn(fix.lure, creep));
    mlr_done(&fix);
}

/* A creep that comes into Area after a pull is drawn at the next one, all the ward's life; none after it. */
TEST(wc3_monster_lure_repeat, a_creep_that_comes_later_is_drawn_at_the_next_pull) {
    mlrFix_t fix; edict_t *late, *later, *after;
    mlr_setup(&fix, mlr_stock);
    mlr_cast(&fix);
    T_NOT_NULL(fix.lure);
    mlr_until(MLR_STOCK_FIRST + 500);
    late = mlr_creep(1100, false);
    /* Zero-windup attacks now land. Keep the 200 HP ward alive through the later pull. */
    late->unit_state->attack1.damageBase = 1;
    mlr_until(MLR_STOCK_FIRST + MLR_STOCK_EVERY - FRAMETIME);
    T_ASSERT(!mlr_drawn(fix.lure, late));
    mlr_until(MLR_STOCK_FIRST + MLR_STOCK_EVERY);
    T_ASSERT(mlr_drawn(fix.lure, late));
    mlr_until(MLR_STOCK_FIRST + 17 * MLR_STOCK_EVERY - 700); /* 38.3 seconds after placement */
    T_ASSERT(fix.lure->health.value > 0 && fix.lure->health.value < 200);
    later = mlr_creep(-1100, false);
    mlr_until(MLR_STOCK_FIRST + 17 * MLR_STOCK_EVERY);
    T_ASSERT(mlr_drawn(fix.lure, later));
    G_FreeEdict(late), G_FreeEdict(later); /* drawn creeps fight on near the caster; their camp mates would help */
    mlr_until(MLR_STOCK_LIFE + 1000);
    after = mlr_creep(900, false);
    mlr_until(MLR_STOCK_LIFE + 1000 + 2 * MLR_STOCK_EVERY);
    T_EQ(after->orders->creep_guard_phase, CREEP_GUARD_IDLE);
    T_NULL(after->goalentity);
    mlr_done(&fix);
}

/* A game saved between two pulls loads with the ward still on its beat: the next pull comes when it would have. */
TEST(wc3_monster_lure_repeat, a_saved_ward_keeps_its_beat) {
    cstring_t path = Test_TempPath("monster-lure-repeat-save.bin");
    mlrFix_t fix; edict_t *late;
    mlr_setup(&fix, mlr_stock);
    mlr_cast(&fix);
    T_NOT_NULL(fix.lure);
    mlr_until(MLR_STOCK_FIRST + 500);
    T_ASSERT(WriteGame(path));
    unit_findstatus(fix.lure, MLR_BIMO)->next_tick = UINT32_MAX;
    T_ASSERT(ReadGame(path));
    late = mlr_creep(1100, false);
    mlr_until(MLR_STOCK_FIRST + MLR_STOCK_EVERY - FRAMETIME);
    T_ASSERT(!mlr_drawn(fix.lure, late));
    mlr_until(MLR_STOCK_FIRST + MLR_STOCK_EVERY);
    T_ASSERT(mlr_drawn(fix.lure, late));
    remove(path);
    mlr_done(&fix);
}

/* A camp asleep at night wakes at the pull and comes to the ward. */
TEST(wc3_monster_lure_repeat, a_sleeping_camp_wakes_and_comes) {
    mlrFix_t fix; edict_t *creep;
    mlr_setup(&fix, mlr_stock);
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    G_SetTimeOfDay(game.constants.duskTimeGameHours); G_UpdateTimeOfDay();
    creep = mlr_creep(1100, true);
    T_ASSERT(G_UnitIsSleeping(creep));
    mlr_cast(&fix);
    T_NOT_NULL(fix.lure);
    mlr_until(MLR_STOCK_FIRST);
    T_ASSERT(mlr_drawn(fix.lure, creep));
    mlr_done(&fix);
}

/* DataA, Number of Lures, is how many wards the cast places, each with its buff. */
TEST(wc3_monster_lure_repeat, number_of_lures_places_that_many_wards) {
    mlrFix_t fix;
    mlr_setup(&fix, mlr_odd);
    T_EQ(mlr_cast(&fix), 3u);
    mlr_done(&fix);
    mlr_setup(&fix, mlr_stock);
    T_EQ(mlr_cast(&fix), 1u);
    mlr_done(&fix);
}

#endif
