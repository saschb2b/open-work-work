#ifdef BZ_TESTS
/*
 * t_blight_growth_clock.c — a script sees every Blight Growth step up to its own moment, not only the last server
 * frame's, and a structure's growth outlives it (#2726, docs/games/warcraft-3/blight.md#the-steps-of-a-frame).
 *
 * Measured in 1.29.2 (tools/parity/probes/blight-growth-clock.j, blight-growth-death.j). The steps were taken in the
 * unit update after the frame's timers, so a timer saw the Blight of the frame before: a Ziggurat that replaced another
 * one 0.5 s old found only that older Blight and was moved to it.
 */
#include "t_utils.h"

/* Stock Abgs (the Ziggurat's) on the Footman and stock Abds (the Farm's) on the Peasant, the fixture archive's units. */
static const char bgk_units[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K\"Abgs\"\n"
    "C;X1;Y3;K\"hpea\"\nC;X2;K\"Abds\"\n"
    "E\n";
static const char bgk_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Dur1\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X1;Y2;K\"Abgs\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K1\n"
    "C;X1;Y3;K\"Abds\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K0\n"
    "E\n";

typedef struct {
    slkTestData_t *units, *abils, *old_units, *old_abils;
} bgkData_t;

static bgkData_t bgk_begin(void) {
    bgkData_t d = { parse_slk_string(bgk_units), parse_slk_string(bgk_abilities) };
    reset_entities();
    setup_test_world();
    d.old_units = G_SetSLKRows("UnitAbilities", d.units), d.old_abils = G_SetSLKRows("AbilityData", d.abils);
    level.time = 1000;
    return d;
}

static void bgk_end(bgkData_t *d) {
    reset_entities();
    G_SetSLKRows("UnitAbilities", d->old_units), G_SetSLKRows("AbilityData", d->old_abils);
    free_slk_rows(d->units), free_slk_rows(d->abils);
}

/* N server frames: the timers, then the unit updates. */
static void bgk_frames(int n) {
    FOR_LOOP(i, n) level.time += FRAMETIME, level.framenum++, G_RunTimers(), G_RunEntities();
}

static edict_t *bgk_source(uint32_t id) { return unit_create(0, id, &MAKE(vec2_t, 0.0f, 0.0f), 270.0f); }

/* The distance east of the origin, in terrain tiles, at which the first tile that is not BLIGHTED starts. */
static int bgk_reach(vec2_t dir, bool blighted) {
    int tile = 0;
    while (tile < 12 && G_IsPointBlighted(&MAKE(vec2_t, dir.x * (tile * 128.0f + 64.0f) + dir.y * 8.0f,
                                                        dir.y * (tile * 128.0f + 64.0f) + dir.x * 8.0f)) == blighted) tile++;
    return tile;
}

/* The step due 0.16 s after the unit's creation reaches the corner 128 east. A timer 0.159 s after sees the ground
 * clear, one at 0.16 s sees the step, and the unit's third step waits for 0.24 s. */
TEST(wc3_blight_growth_clock, a_timer_sees_the_steps_up_to_its_own_moment) {
    bgkData_t d = bgk_begin();
    T_NOT_NULL(bgk_source(MAKEFOURCC('h','f','o','o')));
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string seen = \"\"\n"
        "endglobals\n"
        "function look takes nothing returns nothing\n"
        "  if IsPointBlighted(200.0, 8.0) then\n"
        "    set seen = seen + \"1\"\n"
        "  else\n"
        "    set seen = seen + \"0\"\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.159, false, function look)\n"
        "  call TimerStart(CreateTimer(), 0.16, false, function look)\n"
        "  call TimerStart(CreateTimer(), 0.17, false, function look)\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(seen == \"011\", seen)\n"
        "endfunction\n"));
    bgk_frames(2);
    jass_callbyname(level.vm, "verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    bgk_end(&d);
}

/* A unit made by a timer inside a frame steps from that moment: made at 0.05 s, it reaches 128 east at 0.21 s. */
TEST(wc3_blight_growth_clock, a_unit_made_inside_a_frame_steps_from_there) {
    bgkData_t d = bgk_begin();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string seen = \"\"\n"
        "endglobals\n"
        "function look takes nothing returns nothing\n"
        "  if IsPointBlighted(200.0, 8.0) then\n"
        "    set seen = seen + \"1\"\n"
        "  else\n"
        "    set seen = seen + \"0\"\n"
        "  endif\n"
        "endfunction\n"
        "function make takes nothing returns nothing\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.05, false, function make)\n"
        "  call TimerStart(CreateTimer(), 0.205, false, function look)\n"
        "  call TimerStart(CreateTimer(), 0.21, false, function look)\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(seen == \"01\", seen)\n"
        "endfunction\n"));
    bgk_frames(3);
    jass_callbyname(level.vm, "verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    bgk_end(&d);
}

/* 1.29.2's Ziggurat killed 0.1 s after its creation had the Blight of its whole Area 0.96 s after it, and its Farm
 * cleared as far. Both stopped where they died. */
TEST(wc3_blight_growth_clock, a_dead_source_grows_on) {
    FOR_LOOP(farm, 2) {
        bgkData_t d = bgk_begin();
        if (farm) G_SetBlightRadius(&MAKE(vec2_t, 0.0f, 0.0f), 1280.0f, true);
        edict_t *unit = bgk_source(farm ? MAKEFOURCC('h','p','e','a') : MAKEFOURCC('h','f','o','o'));
        T_NOT_NULL(unit);
        unit_die(unit, NULL);
        bgk_frames(5);
        T_EQ(bgk_reach(MAKE(vec2_t, 1.0f, 0.0f), !farm), 5);
        bgk_frames(5);
        T_EQ(bgk_reach(MAKE(vec2_t, 1.0f, 0.0f), !farm), 7);
        bgk_end(&d);
    }
}

/* A removed source lays no more: the step of 0.16 s, owed in the frame it goes, never comes. */
TEST(wc3_blight_growth_clock, a_removed_source_stops) {
    bgkData_t d = bgk_begin();
    edict_t *unit = bgk_source(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(unit);
    bgk_frames(1);
    G_DeferFreeEdict(unit);
    bgk_frames(1);
    G_RunDeferredFrees();
    bgk_frames(4);
    T_EQ(bgk_reach(MAKE(vec2_t, 1.0f, 0.0f), true), 1);
    bgk_end(&d);
}

/* A site that dies unfinished had laid none and lays none after. */
TEST(wc3_blight_growth_clock, a_dead_site_lays_none) {
    bgkData_t d = bgk_begin();
    edict_t *unit = bgk_source(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(unit);
    memset(level.blight.cells, 0, level.blight.width * level.blight.height);
    G_GetBlightGrowth(unit)->radius = 0.0f;
    unit_die(unit, NULL);
    bgk_frames(5);
    T_EQ(bgk_reach(MAKE(vec2_t, 1.0f, 0.0f), true), 0);
    bgk_end(&d);
}

/* Clearing a circle of three corners or more leaves its northernmost row, by SetBlight and by a dispel alike. Radius
 * 192 (two corners) clears all of its own. Reaches in tiles, as 1.29.2's grids read them. */
TEST(wc3_blight_growth_clock, clearing_leaves_the_north_row_of_a_wide_circle) {
    static struct { float radius; int south, north; } const rows[] = { { 192, 3, 3 }, { 384, 4, 3 }, { 448, 5, 4 }, { 768, 7, 6 } };
    vec2_t const at = { 0.0f, 0.0f }, south = { 0.0f, -1.0f }, north = { 0.0f, 1.0f };
    setup_test_world();
    FOR_LOOP(dispel, 2) FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        G_SetBlightRadius(&at, 1280.0f, true);
        if (dispel) G_DispelBlightRadius(&at, rows[i].radius);
        else G_SetBlightRadius(&at, rows[i].radius, false);
        T_EQ(bgk_reach(south, false), rows[i].south);
        T_EQ(bgk_reach(north, false), rows[i].north);
    }
}
#endif
