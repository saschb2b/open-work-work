#ifdef BZ_TESTS
/* #3071: the order of the region triggers one moment raises. Ours went by registration over all regions. 1.29.2 goes by
 * the cell, the region added to it last first, asks the filters unit by unit, and runs the actions after the moment's
 * other triggers, grouped by registration (tools/parity/probes/region-cell-order.j and region-moment-order.j,
 * docs/games/warcraft-3/region-event-order.md). */
#include "../g_local.h"
#include "script/region_walk.h"
#include "t_utils.h"

/* Region 0 is A (west half), 1 is B (east half), 2 is C (both). Each has a leave trigger and then an enter trigger,
 * registered A, B, C. f and g are the enter and the leave filters, e and l the actions, d the death trigger, each with the
 * unit's number. A step of the test writes its name in front. */
static char const rgo_script[] =
    "globals\n"
    "  string rgo_log = \"\"\n"
    "  region array rgo_region\n"
    "  unit array rgo_unit\n"
    "endglobals\n"
    "function rgo_note takes string what, unit u returns nothing\n"
    "  set rgo_log = rgo_log + what + I2S(GetUnitUserData(u)) + \" \"\n"
    "endfunction\n"
#define RGO_REGION(NAME) \
    "function rgo_f" NAME " takes nothing returns boolean\n" \
    "  call rgo_note(\"f" NAME "\", GetFilterUnit())\n  return true\nendfunction\n" \
    "function rgo_g" NAME " takes nothing returns boolean\n" \
    "  call rgo_note(\"g" NAME "\", GetFilterUnit())\n  return true\nendfunction\n" \
    "function rgo_e" NAME " takes nothing returns nothing\n" \
    "  call rgo_note(\"e" NAME "\", GetEnteringUnit())\nendfunction\n" \
    "function rgo_l" NAME " takes nothing returns nothing\n" \
    "  call rgo_note(\"l" NAME "\", GetLeavingUnit())\nendfunction\n"
    RGO_REGION("A") RGO_REGION("B") RGO_REGION("C")
    "function rgo_death takes nothing returns nothing\n"
    "  call rgo_note(\"d\", GetTriggerUnit())\n"
    "endfunction\n"
    "function rgo_on takes integer i, code f, code e, code g, code l returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set rgo_region[i] = CreateRegion()\n"
    "  call TriggerRegisterLeaveRegion(t, rgo_region[i], Filter(g))\n"
    "  call TriggerAddAction(t, l)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterEnterRegion(t, rgo_region[i], Filter(f))\n"
    "  call TriggerAddAction(t, e)\n"
    "endfunction\n"
    "function rgo_step takes string name returns nothing\n"
    "  set rgo_log = rgo_log + name + \": \"\n"
    "endfunction\n"
    "function rgo_put takes integer i, real x returns nothing\n"
    "  call SetUnitPosition(rgo_unit[i], x, GetUnitY(rgo_unit[i]))\n"
    "endfunction\n"
    "function rgo_in_west takes nothing returns nothing\n"
    "  call rgo_step(\"west\")\n"
    "  call rgo_put(1, 144.0)\n"
    "endfunction\n"
    "function rgo_in_east takes nothing returns nothing\n"
    "  call rgo_step(\"east\")\n"
    "  call rgo_put(1, 400.0)\n"
    "endfunction\n"
    "function rgo_out takes nothing returns nothing\n"
    "  call rgo_step(\"out\")\n"
    "  call rgo_put(1, 900.0)\n"
    "endfunction\n"
    "function rgo_add_halves takes nothing returns nothing\n"
    "  call RegionAddRect(rgo_region[1], Rect(256.0, -512.0, 511.0, 511.0))\n"
    "  call RegionAddRect(rgo_region[0], Rect(0.0, -512.0, 255.0, 511.0))\n"
    "endfunction\n"
    "function rgo_add_a_west_cell takes nothing returns nothing\n"
    "  call RegionAddCell(rgo_region[2], 144.0, GetUnitY(rgo_unit[1]))\n"
    "endfunction\n"
    "function rgo_clear_and_add takes nothing returns nothing\n"
    "  call RegionClearRect(rgo_region[2], Rect(0.0, -512.0, 511.0, 511.0))\n"
    "  call RegionAddRect(rgo_region[2], Rect(0.0, -512.0, 511.0, 511.0))\n"
    "endfunction\n"
    "function rgo_bring_two takes nothing returns nothing\n"
    "  call rgo_put(2, 144.0)\n"
    "endfunction\n"
    "function rgo_clear_log takes nothing returns nothing\n"
    "  set rgo_log = \"\"\n"
    "endfunction\n"
    "function rgo_three_moves takes nothing returns nothing\n"
    "  call rgo_put(1, 144.0)\n"
    "  call rgo_put(2, 900.0)\n"
    "  call rgo_put(3, 144.0)\n"
    "  call rgo_step(\"back\")\n"
    "endfunction\n"
    "function rgo_put_and_kill takes nothing returns nothing\n"
    "  call rgo_put(1, 144.0)\n"
    "  call rgo_put(2, 144.0)\n"
    "  call KillUnit(rgo_unit[2])\n"
    "  call rgo_step(\"back\")\n"
    "endfunction\n"
    "function rgo_make_two takes nothing returns nothing\n"
    "  call CreateUnit(Player(0), 'hfoo', 144.0, 300.0, 0.0)\n"
    "  call CreateUnit(Player(0), 'hfoo', 400.0, 300.0, 0.0)\n"
    "endfunction\n"
    "function rgo_walk_west takes nothing returns nothing\n"
    "  call IssuePointOrder(rgo_unit[1], \"move\", -400.0, GetUnitY(rgo_unit[1]))\n"
    "  call IssuePointOrder(rgo_unit[2], \"move\", -400.0, GetUnitY(rgo_unit[2]))\n"
    "endfunction\n"
    "function rgo_walk_in takes nothing returns nothing\n"
    "  call IssuePointOrder(rgo_unit[3], \"move\", 400.0, GetUnitY(rgo_unit[3]))\n"
    "  call IssuePointOrder(rgo_unit[1], \"move\", 400.0, GetUnitY(rgo_unit[1]))\n"
    "  call IssuePointOrder(rgo_unit[2], \"move\", 400.0, GetUnitY(rgo_unit[2]))\n"
    "endfunction\n"
    "function rgo_verify takes nothing returns nothing\n"
    "  call BJassAssert(rgo_log == \"%s\", \"[\" + rgo_log + \"] not [%s]\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  local integer i = 1\n"
    "  call rgo_on(0, function rgo_fA, function rgo_eA, function rgo_gA, function rgo_lA)\n"
    "  call rgo_on(1, function rgo_fB, function rgo_eB, function rgo_gB, function rgo_lB)\n"
    "  call rgo_on(2, function rgo_fC, function rgo_eC, function rgo_gC, function rgo_lC)\n"
    "  call RegionAddRect(rgo_region[0], Rect(0.0, -512.0, 255.0, 511.0))\n"
    "  call RegionAddRect(rgo_region[1], Rect(256.0, -512.0, 511.0, 511.0))\n"
    "  call RegionAddRect(rgo_region[2], Rect(0.0, -512.0, 511.0, 511.0))\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"
    "  call TriggerAddAction(t, function rgo_death)\n"
    "  loop\n"
    "    exitwhen i > 3\n"
    "    set rgo_unit[i] = CreateUnit(Player(0), 'hfoo', 900.0, -512.0 + 256.0 * i, 180.0)\n"
    "    call SetUnitUserData(rgo_unit[i], i)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "endfunction\n";

static void rgo_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_region_overlap: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Runs each step and `frames` frames after it, then holds the log against `want`. */
static void rgo_run(cstring_t want, uint32_t frames, cstring_t const *steps, uint32_t count) {
    static char script[sizeof(rgo_script) + 1024];
    setup_test_world();
    level.started = level.scriptsStarted = true;
    snprintf(script, sizeof(script), rgo_script, want, want);
    T_ASSERT(run_test_jass(script));
    globals.RunFrame();
    FOR_LOOP(i, count) {
        rgo_call(steps[i]);
        FOR_LOOP(k, frames) globals.RunFrame();
    }
    rgo_call("rgo_verify");
}

#define RGO_RUN(WANT, FRAMES, ...) do { \
    cstring_t const steps[] = { __VA_ARGS__ }; \
    rgo_run(WANT, FRAMES, steps, sizeof(steps) / sizeof(*steps)); \
} while (0)

TEST(wc3_region_overlap, the_region_added_last_comes_first) {
    RGO_RUN("west: fC1 fA1 eC1 eA1 out: gC1 gA1 lC1 lA1 east: fC1 fB1 eC1 eB1 ", 1, "rgo_in_west", "rgo_out", "rgo_in_east");
}

/* Adding a region to its cells again, or clearing and adding it, puts it at the front. */
TEST(wc3_region_overlap, adding_again_moves_a_region_to_the_front) {
    RGO_RUN("west: fA1 fC1 eA1 eC1 out: gA1 gC1 lA1 lC1 west: fC1 fA1 eC1 eA1 ", 1,
            "rgo_add_halves", "rgo_in_west", "rgo_out", "rgo_clear_and_add", "rgo_in_west");
}

TEST(wc3_region_overlap, the_order_belongs_to_the_cell) {
    RGO_RUN("west: fC1 fA1 eC1 eA1 out: gC1 gA1 lC1 lA1 east: fB1 fC1 eB1 eC1 ", 1,
            "rgo_add_halves", "rgo_add_a_west_cell", "rgo_in_west", "rgo_out", "rgo_in_east");
}

TEST(wc3_region_overlap, a_step_leaves_before_it_enters) {
    RGO_RUN("east: gA1 fB1 lA1 eB1 west: gB1 fA1 lB1 eA1 ", 1, "rgo_in_west", "rgo_clear_log", "rgo_in_east", "rgo_in_west");
}

/* The filters run at once, the actions after the script, each registration's together. */
TEST(wc3_region_overlap, actions_are_grouped_by_registration) {
    RGO_RUN("fC1 fA1 gC2 gA2 fC3 fA3 back: eC1 eC3 eA1 eA3 lC2 lA2 ", 1, "rgo_bring_two", "rgo_clear_log", "rgo_three_moves");
}

/* Walkers of one frame too, also when they leave. The one ordered last comes first (#3196). */
TEST(wc3_region_overlap, walkers_leave_grouped) {
    RGO_RUN("gC2 gA2 gC1 gA1 lC2 lC1 lA2 lA1 ", 40, "rgo_in_west", "rgo_bring_two", "rgo_clear_log", "rgo_walk_west");
}

/* Ordered 3, 1, 2, they come in as 2, 1, 3, whatever their age. */
TEST(wc3_region_overlap, the_walker_ordered_last_enters_first) {
    RGO_RUN("fC2 fB2 fC1 fB1 fC3 fB3 eC2 eC1 eC3 eB2 eB1 eB3 ", 40, "rgo_walk_in");
}

/* Made at their spots, the units have no number yet. The first enters C and A, the second C and B. */
TEST(wc3_region_overlap, new_units_are_grouped_by_first_appearance) {
    RGO_RUN("fC0 fA0 fC0 fB0 eC0 eC0 eA0 eB0 ", 1, "rgo_make_two");
}

/* The unit that died in the script enters all the same, after its death. */
TEST(wc3_region_overlap, a_region_action_waits_for_the_other_triggers) {
    RGO_RUN("fC1 fA1 fC2 fA2 d2 back: eC1 eC2 eA1 eA2 ", 1, "rgo_put_and_kill");
}

TEST(wc3_region_overlap, the_order_survives_a_save) {
    vec2_t const west = { 144.0f, 0.0f };
    cstring_t const filename = Test_TempPath("region-overlap.bin");
    RGO_RUN("", 1, "rgo_add_halves");
    uint32_t const a = G_RegionOrderAt(&level.regions[0], &west), c = G_RegionOrderAt(&level.regions[2], &west);
    T_ASSERT(a > c && c > 0);
    T_ASSERT(WriteGame(filename));
    G_ClearRegionRegistry();
    T_ASSERT(ReadGame(filename));
    T_EQ(G_RegionOrderAt(&level.regions[0], &west), a);
    T_EQ(G_RegionOrderAt(&level.regions[2], &west), c);
    G_RegionAddArea(&level.regions[2], &MAKE(box2_t, { 128.0f, -32.0f }, { 160.0f, 32.0f }), false);
    T_ASSERT(G_RegionOrderAt(&level.regions[2], &west) > a);
    remove(filename);
}
#endif
