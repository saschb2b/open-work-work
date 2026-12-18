#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_training_io.h"
#include "../g_save.h"

/* The order of a group's members and of the units a query visits, as 1.29.2 has them (#2035,
 * docs/games/warcraft-3/group-member-order.md). */

static char const gmo_script[] =
    "globals\n"
    "  group picked = null\n"
    "  string seen = \"\"\n"
    "  unit array made\n"
    "endglobals\n"
    "function make takes integer tag, player owner, integer typ, real x, real y returns nothing\n"
    "  set made[tag] = CreateUnit(owner, typ, x, y, 0.0)\n"
    "  call SetUnitUserData(made[tag], tag)\n"
    "endfunction\n"
    "function note takes nothing returns nothing\n"
    "  set seen = seen + I2S(GetUnitUserData(GetEnumUnit())) + \",\"\n"
    "endfunction\n"
    "function visit takes nothing returns boolean\n"
    "  set seen = seen + I2S(GetUnitUserData(GetFilterUnit())) + \",\"\n"
    "  return true\n"
    "endfunction\n"
    "function expect takes string want, string what returns nothing\n"
    "  set seen = \"\"\n"
    "  call ForGroup(picked, function note)\n"
    "  call BJassAssert(seen == want, what + \": \" + seen)\n"
    "endfunction\n"
    "function add takes integer tag returns nothing\n"
    "  call GroupAddUnit(picked, made[tag])\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set picked = CreateGroup()\n"
    "endfunction\n"
    "function one_type takes nothing returns nothing\n"
    "  local integer i = 1\n"
    "  loop\n"
    "    exitwhen i > 4\n"
    "    call make(i, Player(0), 'hfoo', 100.0 * i, 0.0)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  call add(3)\n"
    "  call add(1)\n"
    "  call add(4)\n"
    "  call add(2)\n"
    "  call expect(\"1,2,3,4,\", \"one type keeps its id order whatever is added first\")\n"
    "  call GroupRemoveUnit(picked, made[1])\n"
    "  call add(1)\n"
    "  call expect(\"1,2,3,4,\", \"a unit added again takes its old place\")\n"
    "  call BJassAssert(FirstOfGroup(picked) == made[1], \"first\")\n"
    "endfunction\n"
    /* The issue's Lost Temple setup: a Paladin, a Farm and a Footman made after four Footmen. */
    "function mixed takes nothing returns nothing\n"
    "  call make(71, Player(0), 'hfoo', 100.0, 0.0)\n"
    "  call make(14, Player(0), 'hfoo', 200.0, 0.0)\n"
    "  call make(92, Player(1), 'hfoo', 300.0, 0.0)\n"
    "  call make(35, Player(0), 'hfoo', 400.0, 0.0)\n"
    "  call make(56, Player(0), 'Hpal', 500.0, 0.0)\n"
    "  call make(21, Player(0), 'hhou', 600.0, 300.0)\n"
    "  call make(64, Player(0), 'hfoo', 700.0, 0.0)\n"
    "  call GroupEnumUnitsOfPlayer(picked, Player(0), null)\n"
    "  call expect(\"56,71,14,35,64,21,\", \"a Hero leads, a type stays together, types follow the visits\")\n"
    "endfunction\n"
    "function heroes takes nothing returns nothing\n"
    "  call make(1, Player(0), 'Hpal', 100.0, 0.0)\n"
    "  call make(2, Player(0), 'hfoo', 200.0, 0.0)\n"
    "  call make(3, Player(0), 'Hpal', 300.0, 0.0)\n"
    "  call make(4, Player(0), 'Hpal', 400.0, 0.0)\n"
    "  call add(2)\n"
    "  call add(1)\n"
    "  call add(4)\n"
    "  call add(3)\n"
    "  call expect(\"3,4,1,2,\", \"a Hero with a lower id goes before the higher one, else to the front\")\n"
    "endfunction\n"
    "function remove_two takes nothing returns nothing\n"
    "  call RemoveUnit(made[1])\n"
    "  call RemoveUnit(made[3])\n"
    "endfunction\n"
    "function refill takes nothing returns nothing\n"
    "  call make(5, Player(0), 'hfoo', 500.0, 0.0)\n"
    "  call make(6, Player(0), 'hfoo', 600.0, 0.0)\n"
    "  call make(7, Player(0), 'hfoo', 700.0, 0.0)\n"
    "  call GroupClear(picked)\n"
    "  call add(7)\n"
    "  call add(6)\n"
    "  call add(5)\n"
    "  call add(4)\n"
    "  call add(2)\n"
    "  call expect(\"6,2,5,4,7,\", \"new units take the freed places, the last freed first\")\n"
    "endfunction\n"
    "function creeps takes nothing returns nothing\n"
    "  local integer i = 1\n"
    "  loop\n"
    "    exitwhen i > 3\n"
    "    call make(i, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 100.0 * i, 0.0)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  call make(4, Player(0), 'hfoo', 400.0, 0.0)\n"
    "endfunction\n"
    "function after_start takes nothing returns nothing\n"
    "  call make(5, Player(0), 'hfoo', 500.0, 0.0)\n"
    "  call make(6, Player(0), 'hfoo', 600.0, 0.0)\n"
    "  call make(7, Player(0), 'hfoo', 700.0, 0.0)\n"
    "  call GroupEnumUnitsOfType(picked, \"footman\", null)\n"
    "  call expect(\"1,6,2,5,3,4,7,\", \"the first units after the start go behind the creeps, newest first\")\n"
    "endfunction\n"
    /* group-cells.j: a row of units 32 apart met in cells of 256, each from its newest. */
    "function row takes nothing returns nothing\n"
    "  local integer i = 1\n"
    "  loop\n"
    "    exitwhen i > 10\n"
    "    call make(i, Player(0), 'hfoo', -1000.0 + 32.0 * i, -700.0)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  call make(11, Player(0), 'hfoo', -900.0, -1000.0)\n"
    "endfunction\n"
    "function cells takes nothing returns nothing\n"
    "  local rect r = Rect(-900.0, -900.0, -400.0, -400.0)\n"
    "  set seen = \"\"\n"
    "  call GroupEnumUnitsInRange(picked, -800.0, -800.0, 400.0, Filter(function visit))\n"
    "  call BJassAssert(seen == \"11,8,7,6,5,4,3,2,1,10,9,\", \"range visits: \" + seen)\n"
    "  set seen = \"\"\n"
    "  call GroupEnumUnitsInRect(picked, r, Filter(function visit))\n"
    "  call BJassAssert(seen == \"8,7,6,5,4,10,9,\", \"rect visits: \" + seen)\n"
    "endfunction\n";

static bool gmo_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "Group member order: %s\n", jass_rterror_message(level.vm));
    return false;
}

static bool gmo_run(cstring_t function) {
    reset_entities();
    setup_test_world();
    return run_test_jass(gmo_script) && gmo_call(function);
}

TEST(wc3_group_member_order, one_type_is_listed_in_id_order) { T_ASSERT(gmo_run("one_type")); }

TEST(wc3_group_member_order, heroes_lead_and_types_stay_together) {
    T_ASSERT(gmo_run("mixed"));
    T_ASSERT(gmo_run("heroes"));
}

TEST(wc3_group_member_order, freed_ids_are_given_out_last_freed_first) {
    T_ASSERT(gmo_run("one_type"));
    T_ASSERT(gmo_call("remove_two"));
    G_RunDeferredFrees();
    T_ASSERT(gmo_call("refill"));
}

TEST(wc3_group_member_order, freed_ids_survive_a_save) {
    cstring_t const path = Test_TempPath("wc3-group-ids.sav");
    T_ASSERT(gmo_run("one_type"));
    T_ASSERT(gmo_call("remove_two"));
    G_RunDeferredFrees();
    uint32_t const last = level.group_ids.last;
    T_ASSERT(WriteGame(path));
    memset(&level.group_ids, 0, sizeof(level.group_ids));
    T_ASSERT(ReadGame(path));
    T_EQ(level.group_ids.last, last);
    T_EQ(level.group_ids.num_free, 2u);
    T_ASSERT(gmo_call("refill"));
    remove(path);
}

TEST(wc3_group_member_order, units_after_the_start_go_behind_the_creeps) {
    T_ASSERT(gmo_run("creeps"));
    G_LeaveCreepGroupIds();
    T_ASSERT(gmo_call("after_start"));
}

TEST(wc3_group_member_order, areas_are_visited_cell_by_cell) {
    T_ASSERT(gmo_run("row"));
    /* A Footman's collision size: unit 8 stands in the second cell and touches the first. */
    FOR_LOOP(i, globals.num_edicts) if (globals.edicts[i].group_id) globals.edicts[i].collision = 31.0f;
    T_ASSERT(gmo_call("cells"));
}

TEST(wc3_group_member_order, a_trainee_gets_its_id_when_it_is_done) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(gmo_script)); /* a frame runs the map's script events */
    UnitProfile_t const profile = { .trains = "hfoo" };
    edict_t *bar = SP_SpawnAtLocationNoBirth(FS_SLKKey("hbar"), 0, &MAKE(vec2_t, 0, 0));
    T_NOT_NULL(bar);
    bar->data.UnitProfile = &profile;
    G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    struct game_import saved = training_mute_hud();
    T_ASSERT(SP_TrainUnit(bar, FS_SLKKey("hfoo")));
    edict_t *trainee = bar->build;
    T_NOT_NULL(trainee);
    T_EQ(trainee->group_id, 0u);
    edict_t *made = SP_SpawnAtLocation(FS_SLKKey("hfoo"), 0, &MAKE(vec2_t, 400, 400));
    T_EQ(made->group_id, bar->group_id + 2); /* the queue entry held no id */
    level.started = level.scriptsStarted = true;
    G_SetHealth(trainee, trainee->health.max_value);
    globals.RunFrame();
    T_NULL(bar->build);
    T_EQ(trainee->group_id, made->group_id + 2);
    gi = saved;
    reset_entities();
}
#endif
