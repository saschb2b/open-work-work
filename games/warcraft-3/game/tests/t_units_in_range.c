#ifdef BZ_TESTS
/* #3072: TriggerRegisterUnitInRange dropped its filter and only saw steps across the range. 1.29.2 looks at intervals
 * and takes whoever was not there at the look before (tools/parity/probes/range-looks.j,
 * docs/games/warcraft-3/event-filters.md#units-in-range). */
#include "../g_local.h"
#include "script/region_walk.h"
#include "t_utils.h"

static char const uir_script[] =
    "globals\n"
    "  string uir_log = \"\"\n"
    "  boolean uir_pass = true\n"
    "  unit uir_watched = null\n"
    "  unit uir_a = null\n"
    "endglobals\n"
    "function uir_filter takes nothing returns boolean\n"
    "  set uir_log = uir_log + \"f \" + GetUnitName(GetFilterUnit()) + \"|\"\n"
    "  call BJassAssert(GetTriggerUnit() == GetFilterUnit(), \"a range filter has its unit as trigger unit\")\n"
    "  return uir_pass\n"
    "endfunction\n"
    "function uir_range takes nothing returns nothing\n"
    "  set uir_log = uir_log + \"range \" + GetUnitName(GetTriggerUnit()) + \"|\"\n"
    "endfunction\n"
    "function uir_second takes nothing returns nothing\n"
    "  set uir_log = uir_log + \"second|\"\n"
    "endfunction\n"
    "function uir_on takes real range, boolexpr filter, code action returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterUnitInRange(t, uir_watched, range, filter)\n"
    "  call TriggerAddAction(t, action)\n"
    "endfunction\n"
    "function uir_watch takes nothing returns nothing\n"
    "  call uir_on(300.0, Filter(function uir_filter), function uir_range)\n"
    "endfunction\n"
    "function uir_watch_two takes nothing returns nothing\n"
    "  call uir_on(200.0, null, function uir_range)\n"
    "  call uir_on(300.0, null, function uir_second)\n"
    "endfunction\n"
    "function uir_refuse takes nothing returns nothing\n"
    "  set uir_pass = false\n"
    "endfunction\n"
    "function uir_allow takes nothing returns nothing\n"
    "  set uir_pass = true\n"
    "endfunction\n"
    "function uir_put takes real x returns nothing\n"
    "  call SetUnitX(uir_a, x)\n"
    "endfunction\n"
    "function uir_away takes nothing returns nothing\n"
    "  call uir_put(900.0)\n"
    "endfunction\n"
    "function uir_back takes nothing returns nothing\n"
    "  call uir_put(150.0)\n"
    "endfunction\n"
    "function uir_away_and_back takes nothing returns nothing\n"
    "  call uir_put(900.0)\n"
    "  call uir_put(150.0)\n"
    "endfunction\n"
    "function uir_at_250 takes nothing returns nothing\n"
    "  call uir_put(250.0)\n"
    "endfunction\n"
    "function uir_at_310 takes nothing returns nothing\n"
    "  call uir_put(310.0)\n"
    "endfunction\n"
    "function uir_at_320 takes nothing returns nothing\n"
    "  call uir_put(320.0)\n"
    "endfunction\n"
    "function uir_hide takes nothing returns nothing\n"
    "  call ShowUnit(uir_a, false)\n"
    "endfunction\n"
    "function uir_show takes nothing returns nothing\n"
    "  call ShowUnit(uir_a, true)\n"
    "endfunction\n"
    "function uir_kill takes nothing returns nothing\n"
    "  call KillUnit(uir_a)\n"
    "endfunction\n"
    "function uir_revive takes nothing returns nothing\n"
    "  call BJassAssert(ReviveHero(uir_a, 150.0, 0.0, false), \"ReviveHero\")\n"
    "endfunction\n"
    "function uir_hide_watched takes nothing returns nothing\n"
    "  call ShowUnit(uir_watched, false)\n"
    "endfunction\n"
    "function uir_kill_watched takes nothing returns nothing\n"
    "  call KillUnit(uir_watched)\n"
    "endfunction\n"
    "function uir_verify takes nothing returns nothing\n"
    "  call BJassAssert(uir_log == \"%s\", \"[\" + uir_log + \"] not [%s]\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set uir_watched = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set uir_a = CreateUnit(Player(0), '%s', 150.0, 0.0, 0.0)\n"
    "endfunction\n";

static edict_t *uir_unit(uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id) return g_edicts + i;
    return NULL;
}

static void uir_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_units_in_range: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Makes the watched Footman and a unit 150 from it, then runs each step and a frame after it, and holds the log
 * against `want`. The collisions are the stock ones. */
static void uir_run(cstring_t type, cstring_t want, cstring_t const *steps, uint32_t count) {
    static char script[sizeof(uir_script) + 1024];
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    level.started = level.scriptsStarted = true;
    snprintf(script, sizeof(script), uir_script, want, want, type);
    T_ASSERT(run_test_jass(script));
    edict_t *watched = uir_unit(MAKEFOURCC('h','f','o','o')), *other = uir_unit(*(uint32_t const *)type);
    T_NOT_NULL(watched); T_NOT_NULL(other);
    if (!watched || !other) return;
    watched->collision = 31.0f, other->collision = 16.0f;
    watched->think = other->think = NULL;
    globals.RunFrame();
    FOR_LOOP(i, count) {
        uir_call(steps[i]);
        globals.RunFrame();
    }
    uir_call("uir_verify");
    reset_entities();
}

#define UIR_RUN(TYPE, WANT, ...) do { \
    static cstring_t const steps[] = { __VA_ARGS__ }; \
    uir_run(TYPE, WANT, steps, sizeof(steps) / sizeof(steps[0])); \
} while (0)

#define UIR_PEASANT "f hpea|range hpea|"

TEST(wc3_units_in_range, a_unit_that_stands_there_counts) { UIR_RUN("hpea", UIR_PEASANT, "uir_watch", "uir_allow"); }

TEST(wc3_units_in_range, a_unit_counts_again_once_it_was_away_at_a_look) {
    UIR_RUN("hpea", UIR_PEASANT UIR_PEASANT, "uir_watch", "uir_away", "uir_back", "uir_away_and_back");
}

TEST(wc3_units_in_range, a_refused_unit_is_asked_again_only_when_it_comes_again) {
    UIR_RUN("hpea", "f hpea|" UIR_PEASANT, "uir_refuse", "uir_watch", "uir_allow", "uir_away", "uir_back");
}

TEST(wc3_units_in_range, a_unit_that_is_shown_there_counts) {
    UIR_RUN("hpea", UIR_PEASANT UIR_PEASANT, "uir_watch", "uir_hide", "uir_show");
}

TEST(wc3_units_in_range, a_hero_that_is_revived_there_counts) {
    UIR_RUN("Hpal", "f Hpal|range Hpal|f Hpal|range Hpal|", "uir_watch", "uir_kill", "uir_revive");
}

/* A Peasant's collision of 16 reaches into 300 from 310, not from 320. */
TEST(wc3_units_in_range, the_range_reaches_the_units_edge) {
    UIR_RUN("hpea", UIR_PEASANT, "uir_away", "uir_watch", "uir_at_310");
}

TEST(wc3_units_in_range, the_range_ends_at_the_units_edge) { UIR_RUN("hpea", "", "uir_away", "uir_watch", "uir_at_320"); }

TEST(wc3_units_in_range, a_hidden_watched_unit_still_watches) {
    UIR_RUN("hpea", UIR_PEASANT, "uir_away", "uir_watch", "uir_hide_watched", "uir_back");
}

TEST(wc3_units_in_range, a_dead_watched_unit_still_watches) {
    UIR_RUN("hpea", UIR_PEASANT, "uir_away", "uir_watch", "uir_kill_watched", "uir_back");
}

TEST(wc3_units_in_range, each_registration_has_its_own_range) {
    UIR_RUN("hpea", "second|range hpea|", "uir_away", "uir_watch_two", "uir_at_250", "uir_back");
}
#endif
