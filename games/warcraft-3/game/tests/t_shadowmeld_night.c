#ifdef BZ_TESTS
#include "t_utils.h"

/* Shadowmeld's Day/Night Duration (Shm2, #2039), probes meld-night/meld-cycles/meld-floor in 1.29.2 (stock Shm1 1.5,
 * Shm2 2.5): an Archer standing at nightfall hides 2.5 s after night falls, not after the 1.5 s fade. Night fills a
 * per-unit counter and day drains it at the same rate, between 0 and Shm2: after a 0.6 s day the Archers hid 0.65 s
 * into the night, after 1.15 s 1.2 s, after 1.5 s 1.55 s, and after a 4 s day 2.5 s again. A day reveals them at once
 * and doesn't restart the fade. */

#define SMN_ASHM MAKEFOURCC('A', 's', 'h', 'm') // Shadow Meld
#define SMN_NIGHT_MS 2000 // ms; the fixture's Shm2 (DataB) 2.0, not stock 2.5
#define SMN_STEP_MS 50 // ms; one server frame per ability update

static char const smn_slk[] =
    "ID;PWXL;N;E14;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y2;X1;K\"Ashm\"\nC;Y2;X2;K\"Ashm\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"1.0\"\nC;Y2;X5;K\"2.0\"\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *unit;
} smnFix_t;

static void smn_hour(float hour) { G_SetTimeOfDay(hour); G_UpdateTimeOfDay(); }

static edict_t *smn_archer(float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('e', 'a', 'r', 'c'), x, 0);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->movetype = MOVETYPE_STEP;
    unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = 300;
    unit->unit_state->overrides.added[0] = SMN_ASHM;
    ARRAY_COUNT(unit->unit_state->overrides.added) = 1;
    unit->stand = unit_stand;
    unit_stand(unit);
    return unit;
}

/* An Archer of player 0 standing at the origin, made by day and updated once; player 1 watches. */
static void smn_setup(smnFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(smn_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    smn_hour(12.0f);
    fix->unit = smn_archer(0);
    S_RunAbilityUpdates(fix->unit);
}

static void smn_done(smnFix_t *fix) { G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows); }

/* Runs the unit's updates frame by frame for ms. */
static void smn_run(smnFix_t *fix, uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += SMN_STEP_MS) level.time += SMN_STEP_MS, S_RunAbilityUpdates(fix->unit);
}

static bool smn_hidden(smnFix_t *fix) { return S_UnitIsInvisibleToPlayer(fix->unit, 1); }

/* Night falls; the Archer must stay visible for wait - one frame and hide on the next. */
static void smn_night_hides_after(smnFix_t *fix, uint32_t wait) {
    smn_hour(game.constants.duskTimeGameHours + 0.5f);
    smn_run(fix, wait - SMN_STEP_MS);
    T_ASSERT(!smn_hidden(fix));
    smn_run(fix, SMN_STEP_MS);
    T_ASSERT(smn_hidden(fix));
}

TEST(wc3_shadowmeld_night, standing_at_nightfall_hides_after_the_day_night_duration) {
    smnFix_t fix;
    smn_setup(&fix);
    smn_run(&fix, 3000);
    T_ASSERT(!smn_hidden(&fix));
    smn_night_hides_after(&fix, SMN_NIGHT_MS);
    smn_done(&fix);
}

TEST(wc3_shadowmeld_night, a_short_day_drains_the_counter_by_its_length) {
    smnFix_t fix;
    smn_setup(&fix);
    smn_night_hides_after(&fix, SMN_NIGHT_MS);
    smn_run(&fix, 1000);
    smn_hour(12.0f);
    smn_run(&fix, SMN_STEP_MS);
    T_ASSERT(!smn_hidden(&fix)); /* day shows it at once */
    smn_run(&fix, 600 - SMN_STEP_MS);
    smn_night_hides_after(&fix, 600); /* not the 1.0 s fade again, not the whole Shm2 */
    smn_done(&fix);
}

TEST(wc3_shadowmeld_night, a_long_day_empties_it) {
    smnFix_t fix;
    smn_setup(&fix);
    smn_night_hides_after(&fix, SMN_NIGHT_MS);
    smn_hour(12.0f);
    smn_run(&fix, 4000);
    smn_night_hides_after(&fix, SMN_NIGHT_MS);
    smn_done(&fix);
}

/* With fixture DayLength = 480 and DayHours = 24, a small step across the authored boundary
 * leaves us inside the measured 0.01 game-hour window. */
static void smn_enter_clock_boundary(float hour) {
    smn_hour(hour - 0.001f);
    G_UpdateTimeOfDay();
    T_ASSERT(G_GetTimeOfDay() > hour && G_GetTimeOfDay() < hour + 0.01f);
}

static void smn_pass_clock_boundary(float hour) {
    for (int i = 0; i < 5 && G_GetTimeOfDay() < hour + 0.01f; i++) G_UpdateTimeOfDay();
    T_ASSERT(G_GetTimeOfDay() >= hour + 0.01f);
}

TEST(wc3_shadowmeld_night, archers_born_either_side_of_running_dusk) {
    smnFix_t fix;
    float const dusk = 18.0f;
    smn_setup(&fix);
    smn_enter_clock_boundary(dusk);
    edict_t *early = smn_archer(250);
    T_ASSERT(!S_UnitIsInvisibleToPlayer(early, 1));
    S_RunAbilityUpdates(early);
    T_ASSERT(!S_UnitIsInvisibleToPlayer(early, 1));
    smn_pass_clock_boundary(dusk);
    edict_t *late = smn_archer(500);
    T_ASSERT(S_UnitIsInvisibleToPlayer(late, 1));
    for (uint32_t t = 0; t < SMN_NIGHT_MS; t += SMN_STEP_MS) {
        level.time += SMN_STEP_MS;
        S_RunAbilityUpdates(fix.unit);
        S_RunAbilityUpdates(early);
        T_EQ(smn_hidden(&fix), S_UnitIsInvisibleToPlayer(early, 1));
    }
    T_ASSERT(S_UnitIsInvisibleToPlayer(early, 1));
    smn_done(&fix);
}

TEST(wc3_shadowmeld_night, running_dawn_follows_the_map_threshold) {
    smnFix_t fix;
    smn_setup(&fix);
    float const old_dawn = game.constants.dawnTimeGameHours;
    game.constants.dawnTimeGameHours = 5.0f;
    smn_enter_clock_boundary(5.0f);
    T_ASSERT(G_IsNight());
    T_ASSERT(S_UnitIsInvisibleToPlayer(smn_archer(250), 1));
    smn_pass_clock_boundary(5.0f);
    T_ASSERT(!G_IsNight());
    T_ASSERT(!S_UnitIsInvisibleToPlayer(smn_archer(500), 1));
    game.constants.dawnTimeGameHours = old_dawn;
    smn_done(&fix);
}

TEST(wc3_shadowmeld_night, resuming_after_a_scripted_retarget_inside_dusk_keeps_the_phase) {
    smnFix_t fix;
    smn_setup(&fix);
    smn_hour(20.0f);
    smn_hour(18.002f);
    T_ASSERT(G_IsNight());
    G_UpdateTimeOfDay();
    T_ASSERT(G_GetTimeOfDay() < 18.01f);
    T_ASSERT(G_IsNight());
    smn_pass_clock_boundary(18.0f);
    T_ASSERT(G_IsNight());
    smn_done(&fix);
}

TEST(wc3_save, shadowmeld_running_dusk_round_trips) {
    cstring_t save = Test_TempPath("shadowmeld-running-dusk.bin");
    smnFix_t fix;
    smn_setup(&fix);
    smn_enter_clock_boundary(18.0f);
    T_ASSERT(!G_IsNight());
    T_ASSERT(WriteGame(save));
    smn_pass_clock_boundary(18.0f);
    T_ASSERT(G_IsNight());
    T_ASSERT(ReadGame(save));
    T_ASSERT(!G_IsNight());
    smn_pass_clock_boundary(18.0f);
    T_ASSERT(G_IsNight());
    remove(save);
    smn_done(&fix);
}

TEST(wc3_save, shadowmeld_night_counter_round_trips) {
    cstring_t save = Test_TempPath("shadowmeld-night.bin");
    smnFix_t fix;
    uint32_t number;
    smn_setup(&fix);
    smn_hour(game.constants.duskTimeGameHours + 0.5f);
    smn_run(&fix, 1000);
    number = fix.unit->s.number;
    T_ASSERT(WriteGame(save));
    smn_run(&fix, 2000);
    T_ASSERT(smn_hidden(&fix));
    T_ASSERT(ReadGame(save));
    fix.unit = g_edicts + number;
    T_ASSERT(!smn_hidden(&fix));
    smn_run(&fix, SMN_NIGHT_MS - 1000 - SMN_STEP_MS);
    T_ASSERT(!smn_hidden(&fix));
    smn_run(&fix, SMN_STEP_MS);
    T_ASSERT(smn_hidden(&fix));
    remove(save);
    smn_done(&fix);
}
#endif
