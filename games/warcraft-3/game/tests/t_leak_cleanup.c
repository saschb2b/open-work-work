#ifdef BZ_TESTS
/*
 * t_leak_cleanup.c - the memory-leak cleanup idioms nearly every custom map uses, from the classic tutorial
 * "Triggers - Memory Leaks and Custom Scripts" (emjlr3): DestroyGroup after ForGroup, RemoveLocation, DestroyForce,
 * RemoveRect, DestroyLightning, DestroyTextTag, DestroyTimer (also running, also from its own callback), a run-once
 * trigger that destroys itself, floating text with a lifespan, and maps that never clean up at all. 1.29.2 plays every
 * one of them without an error; a handle that was destroyed is dead (natives given it do nothing) and stays distinct
 * from every handle made after it. docs/games/warcraft-3/leak-cleanup-idioms.md has the table.
 */
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"

#define LC_FRAMES_PER_S 10 // frames; FRAMETIME is 100 ms

/* Inner Fire as 1.29.2's AbilityData.slk has it (cost 35, range 500, 60 s, BuffID Binf) for the dummy caster. */
static char const lc_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\n"
    "C;X5;K35\nC;X6;K1\nC;X7;K500\nC;X8;K60\nC;X9;K60\nC;X10;K\"Binf\"\n"
    "E\n";

/* The game's own frame, as the server runs it: timers, trigger events, entities, deferred frees. */
static void lc_frames(uint32_t count) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

/* Calls a script function as a trigger action would; false on a runtime error. */
static bool lc_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    jass_runevents(level.vm);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_leak_cleanup %s: %s\n", function, jass_rterror_message(level.vm));
    return false;
}

/* GUI "Pick every unit in (Units within 512 of (Center of (Playable map area)))" with both leaks fixed by custom
 * script, as the tutorial teaches it; then the destroyed group and removed point are used again, as maps that share
 * udg_TempGroup between triggers do. Retail: the group and the point are dead, every native given them does nothing
 * and reads as for null, and destroying them again or destroying null is no error. */
TEST(wc3_leak_cleanup, picked_group_and_point_are_destroyed_after_forgroup) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer udg_n = 0\n"
        "  group udg_g = null\n"
        "  location udg_p = null\n"
        "  integer udg_picked = 0\n"
        "  unit udg_u = null\n"
        "endglobals\n"
        "function CountOne takes nothing returns nothing\n"
        "  set udg_n = udg_n + 1\n"
        "endfunction\n"
        "function Count takes group g returns integer\n"
        "  set udg_n = 0\n"
        "  call ForGroup(g, function CountOne)\n"
        "  return udg_n\n"
        "endfunction\n"
        "function Near takes location p returns group\n"
        "  local group g = CreateGroup()\n"
        "  call GroupEnumUnitsInRangeOfLoc(g, p, 512.0, null)\n"
        "  return g\n"
        "endfunction\n"
        "function Pick takes nothing returns nothing\n"
        "  set udg_picked = udg_picked + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set udg_u = CreateUnit(Player(0), 'hfoo', 100.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(0), 'hfoo', -100.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(0), 'hfoo', 2000.0, 0.0, 0.0)\n"
        "  set udg_p = Location(0.0, 0.0)\n"
        "  set udg_g = Near(udg_p)\n"
        "  call ForGroup(udg_g, function Pick)\n"
        "  call DestroyGroup(udg_g)\n"
        "  call RemoveLocation(udg_p)\n"
        "  call BJassAssert(udg_picked == 2, \"both units within 512 are picked\")\n"
        "  call BJassAssert(Count(udg_g) == 0, \"a destroyed group counts no unit\")\n"
        "  call BJassAssert(not IsUnitInGroup(udg_u, udg_g), \"a destroyed group holds no unit\")\n"
        "  call BJassAssert(not GroupAddUnit(udg_g, udg_u), \"a destroyed group takes no unit\")\n"
        "  call ForGroup(udg_g, function Pick)\n"
        "  call BJassAssert(udg_picked == 2, \"ForGroup of a destroyed group picks nothing\")\n"
        "  call BJassAssert(GetLocationX(udg_p) == 0.0, \"a removed location reads 0\")\n"
        "  call MoveLocation(udg_p, 50.0, 50.0)\n"
        "  call BJassAssert(GetLocationY(udg_p) == 0.0, \"a removed location does not move\")\n"
        "  call BJassAssert(udg_g != null and udg_p != null, \"destroyed handles are not null\")\n"
        "  call DestroyGroup(udg_g)\n"
        "  call RemoveLocation(udg_p)\n"
        "  call DestroyGroup(null)\n"
        "  call RemoveLocation(null)\n"
        "  set udg_g = Near(udg_p)\n"
        "  call BJassAssert(Count(udg_g) == 0, \"a removed location's range holds no unit\")\n"
        "  call DestroyGroup(udg_g)\n"
        "endfunction\n"));
}

/* A destroyed group's handle never names the group made after it. G_AllocJassGroup gives the destroyed group's slot
 * to the next CreateGroup at once, and the handle kept only the pointer: the stale udg_TempGroup of one trigger added
 * units to (and compared equal to) the next trigger's new group. 1.29.2 gives the new group a handle of its own. */
TEST(wc3_leak_cleanup, destroyed_group_is_not_the_group_made_after_it) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer udg_n = 0\n"
        "  group udg_old = null\n"
        "  group udg_new = null\n"
        "  unit udg_u = null\n"
        "  integer udg_old_id = 0\n"
        "endglobals\n"
        "function CountOne takes nothing returns nothing\n"
        "  set udg_n = udg_n + 1\n"
        "endfunction\n"
        "function Count takes group g returns integer\n"
        "  set udg_n = 0\n"
        "  call ForGroup(g, function CountOne)\n"
        "  return udg_n\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set udg_u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set udg_old = CreateGroup()\n"
        "  set udg_old_id = GetHandleId(udg_old)\n"
        "  call DestroyGroup(udg_old)\n"
        "  set udg_new = CreateGroup()\n"
        "  call BJassAssert(udg_old != udg_new, \"a destroyed group is not the next group\")\n"
        "  call BJassAssert(GetHandleId(udg_old) == udg_old_id, \"a destroyed group keeps its id\")\n"
        "  call BJassAssert(not GroupAddUnit(udg_old, udg_u), \"the destroyed group takes no unit\")\n"
        "  call BJassAssert(Count(udg_new) == 0, \"the next group did not get it\")\n"
        "  call BJassAssert(GroupAddUnit(udg_new, udg_u), \"the next group takes the unit\")\n"
        "  call BJassAssert(Count(udg_old) == 0, \"the destroyed group still counts none\")\n"
        "  call DestroyGroup(udg_old)\n"
        "  call BJassAssert(IsUnitInGroup(udg_u, udg_new), \"destroying the old group again leaves the next one\")\n"
        "endfunction\n"));
}

/* A save holding a live group and a destroyed one: after the load the live group's handle still works, the destroyed
 * one is still dead, and once the live group is destroyed after the load the next CreateGroup in
 * its slot is again a group of its own (the lifetime is not saved; the load gives each live group a new one). */
TEST(wc3_leak_cleanup, group_lifetimes_survive_a_save) {
    cstring_t filename = Test_TempPath("wc3-leak-cleanup-groups.sav");

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  group udg_live = null\n"
        "  group udg_dead = null\n"
        "  group udg_next = null\n"
        "  unit udg_u = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set udg_u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set udg_dead = CreateGroup()\n"
        "  call DestroyGroup(udg_dead)\n"
        "  set udg_live = CreateGroup()\n"
        "  call GroupAddUnit(udg_live, udg_u)\n"
        "endfunction\n"
        "function AfterLoad takes nothing returns nothing\n"
        "  call BJassAssert(IsUnitInGroup(udg_u, udg_live), \"the live group keeps its unit\")\n"
        "  call BJassAssert(not GroupAddUnit(udg_dead, udg_u), \"the destroyed group stays dead\")\n"
        "  call DestroyGroup(udg_live)\n"
        "  set udg_next = CreateGroup()\n"
        "  call BJassAssert(udg_next != udg_live, \"the next group is not the one destroyed after the load\")\n"
        "  call BJassAssert(not GroupAddUnit(udg_live, udg_u), \"the group destroyed after the load takes no unit\")\n"
        "  call BJassAssert(not IsUnitInGroup(udg_u, udg_next), \"the next group did not get it\")\n"
        "endfunction\n"));
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    T_ASSERT(lc_call("AfterLoad"));
    remove(filename);
}

/* RemoveLocation on a location another variable still holds: both name the removed location, which reads 0. */
TEST(wc3_leak_cleanup, removed_location_is_removed_for_every_variable) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  location udg_p = null\n"
        "  location udg_q = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set udg_p = Location(300.0, 400.0)\n"
        "  set udg_q = udg_p\n"
        "  call RemoveLocation(udg_p)\n"
        "  call BJassAssert(GetLocationX(udg_q) == 0.0, \"the other variable's location is removed too\")\n"
        "  call BJassAssert(udg_p == udg_q, \"both still name one location\")\n"
        "  call RemoveLocation(udg_q)\n"
        "  set udg_p = Location(1.0, 2.0)\n"
        "  call BJassAssert(udg_p != udg_q, \"a new location is not the removed one\")\n"
        "  call BJassAssert(GetLocationX(udg_p) == 1.0, \"the new location reads its own x\")\n"
        "endfunction\n"));
}

/* DestroyGroup of the group ForGroup is walking, from its own callback: as in 1.29.2 the walk goes on to every unit
 * the group held when it began (probe: 3 of 3), without an error, and the group is destroyed afterwards. */
TEST(wc3_leak_cleanup, group_destroyed_inside_its_own_forgroup) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer udg_n = 0\n"
        "  group udg_g = null\n"
        "  integer udg_picked = 0\n"
        "endglobals\n"
        "function CountOne takes nothing returns nothing\n"
        "  set udg_n = udg_n + 1\n"
        "endfunction\n"
        "function Count takes group g returns integer\n"
        "  set udg_n = 0\n"
        "  call ForGroup(g, function CountOne)\n"
        "  return udg_n\n"
        "endfunction\n"
        "function Pick takes nothing returns nothing\n"
        "  set udg_picked = udg_picked + 1\n"
        "  call DestroyGroup(udg_g)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set udg_g = CreateGroup()\n"
        "  call GroupAddUnit(udg_g, CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0))\n"
        "  call GroupAddUnit(udg_g, CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0))\n"
        "  call GroupAddUnit(udg_g, CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0))\n"
        "  call ForGroup(udg_g, function Pick)\n"
        "  call BJassAssert(udg_picked == 3, \"the walk goes on to every unit\")\n"
        "  call BJassAssert(Count(udg_g) == 0, \"the group is destroyed after the walk\")\n"
        "endfunction\n"));
}

/* DestroyForce, RemoveRect, DestroyLightning, DestroyTextTag and DestroyTimer: each kills its handle, natives given it
 * afterwards do nothing, and a second destroy or a null one is no error. */
TEST(wc3_leak_cleanup, every_destroy_native_takes_a_dead_or_null_handle) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  force udg_f = null\n"
        "  rect udg_r = null\n"
        "  lightning udg_l = null\n"
        "  texttag udg_t = null\n"
        "  timer udg_tm = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set udg_f = CreateForce()\n"
        "  call ForceAddPlayer(udg_f, Player(0))\n"
        "  call DestroyForce(udg_f)\n"
        "  call BJassAssert(not IsPlayerInForce(Player(0), udg_f), \"a destroyed force holds no player\")\n"
        "  call ForceAddPlayer(udg_f, Player(1))\n"
        "  call BJassAssert(not IsPlayerInForce(Player(1), udg_f), \"a destroyed force takes no player\")\n"
        "  call DestroyForce(udg_f)\n"
        "  call DestroyForce(null)\n"
        "  set udg_r = Rect(-100.0, -100.0, 300.0, 300.0)\n"
        "  call RemoveRect(udg_r)\n"
        "  call BJassAssert(GetRectCenterX(udg_r) == 0.0, \"a removed rect reads 0\")\n"
        "  call BJassAssert(GetRectMaxX(udg_r) == 0.0, \"a removed rect has no corner\")\n"
        "  call RemoveRect(udg_r)\n"
        "  call RemoveRect(null)\n"
        "  set udg_l = AddLightning(\"CLPB\", true, 0.0, 0.0, 300.0, 0.0)\n"
        "  call BJassAssert(DestroyLightning(udg_l), \"a live lightning is destroyed\")\n"
        "  call BJassAssert(not DestroyLightning(udg_l), \"a destroyed lightning is not destroyed again\")\n"
        "  call BJassAssert(not DestroyLightning(null), \"null is no lightning\")\n"
        "  set udg_t = CreateTextTag()\n"
        "  call DestroyTextTag(udg_t)\n"
        "  call DestroyTextTag(udg_t)\n"
        "  call DestroyTextTag(null)\n"
        "  set udg_tm = CreateTimer()\n"
        "  call DestroyTimer(udg_tm)\n"
        "  call DestroyTimer(udg_tm)\n"
        "  call DestroyTimer(null)\n"
        "  call BJassAssert(TimerGetRemaining(udg_tm) == 0.0, \"a destroyed timer has nothing left\")\n"
        "endfunction\n"));
}

/* DestroyTimer on a running timer: its callback never runs. A periodic timer destroying itself from its callback
 * (GetExpiredTimer) runs the rest of that callback and never fires again. */
TEST(wc3_leak_cleanup, timer_destroyed_running_or_from_its_callback_fires_no_more) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer udg_running = 0\n"
        "  integer udg_self = 0\n"
        "  integer udg_after = 0\n"
        "endglobals\n"
        "function Running takes nothing returns nothing\n"
        "  set udg_running = udg_running + 1\n"
        "endfunction\n"
        "function Self takes nothing returns nothing\n"
        "  set udg_self = udg_self + 1\n"
        "  call DestroyTimer(GetExpiredTimer())\n"
        "  set udg_after = udg_after + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local timer t = CreateTimer()\n"
        "  call TimerStart(t, 0.5, true, function Running)\n"
        "  call DestroyTimer(t)\n"
        "  call TimerStart(CreateTimer(), 0.3, true, function Self)\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call BJassAssert(udg_running == 0, \"a timer destroyed while running never fires\")\n"
        "  call BJassAssert(udg_self == 1, \"a timer destroyed from its callback fires once\")\n"
        "  call BJassAssert(udg_after == 1, \"the callback runs on after DestroyTimer\")\n"
        "endfunction\n"));
    lc_frames(3 * LC_FRAMES_PER_S);
    T_ASSERT(lc_call("Check"));
}

/* A run-once trigger: its actions end with DestroyTrigger(GetTriggeringTrigger()), and actions after it in the same
 * function still run. The periodic event fires it once. */
TEST(wc3_leak_cleanup, run_once_trigger_destroys_itself_while_it_runs) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer udg_runs = 0\n"
        "  integer udg_after = 0\n"
        "endglobals\n"
        "function Once takes nothing returns nothing\n"
        "  set udg_runs = udg_runs + 1\n"
        "  call DestroyTrigger(GetTriggeringTrigger())\n"
        "  set udg_after = udg_after + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterTimerEvent(t, 0.5, true)\n"
        "  call TriggerAddAction(t, function Once)\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call BJassAssert(udg_runs == 1, \"a run-once trigger runs once\")\n"
        "  call BJassAssert(udg_after == 1, \"its actions run on after DestroyTrigger\")\n"
        "endfunction\n"));
    lc_frames(3 * LC_FRAMES_PER_S);
    T_ASSERT(lc_call("Check"));
}

/* The dummy caster: a unit made in the trigger, given Inner Fire and a 2 s generic expiration timer, ordered to cast
 * on each picked unit in the same run (the tutorial's "Pick every unit ... Unit - Order (Last created unit) to Human
 * Priest - Inner Fire (Picked unit)"). It casts long before the timer ends and dies with it, as in 1.29.2
 * (tools/parity/probes/leak-cleanup.j, a Sorceress casting Slow). */
TEST(wc3_leak_cleanup, dummy_caster_casts_before_its_expiration_timer) {
    slkTestData_t *rows = parse_slk_string(lc_abilities), *old;

    reset_entities();
    setup_test_world();
    level.time = 5000;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Ainf]\nOrder=innerfire\nOrderon=innerfireon\nOrderoff=innerfireoff\n"));
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit udg_target = null\n"
        "  unit udg_dummy = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set udg_target = CreateUnit(Player(0), 'hfoo', 200.0, 0.0, 0.0)\n"
        "  set udg_dummy = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "endfunction\n"
        "function Dummy takes nothing returns nothing\n"
        "  call UnitAddAbility(udg_dummy, 'Ainf')\n"
        "  call BlzSetUnitMaxMana(udg_dummy, 500)\n"
        "  call SetUnitState(udg_dummy, ConvertUnitState(2), 500.0)\n"
        "  call UnitApplyTimedLife(udg_dummy, 'BTLF', 2.00)\n"
        "  call BJassAssert(IssueTargetOrder(udg_dummy, \"innerfire\", udg_target), \"the dummy takes the order\")\n"
        "endfunction\n"
        "function Cast takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAbilityLevel(udg_target, 'Binf') > 0, \"the target has Inner Fire\")\n"
        "  call BJassAssert(GetWidgetLife(udg_dummy) > 0.0, \"the dummy still lives\")\n"
        "endfunction\n"
        "function Expired takes nothing returns nothing\n"
        "  call BJassAssert(GetWidgetLife(udg_dummy) <= 0.0, \"the dummy expired\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(udg_target, 'Binf') > 0, \"Inner Fire outlives its caster\")\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) ent->targtype = TARG_GROUND;
    T_ASSERT(lc_call("Dummy")); /* the fixture's hfoo has no targType; 1.29.2's is ground */
    lc_frames(LC_FRAMES_PER_S);
    T_ASSERT(lc_call("Cast"));
    lc_frames(2 * LC_FRAMES_PER_S);
    T_ASSERT(lc_call("Expired"));
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A map that never cleans up: 100,000 locations and 10,000 groups leaked in one go, as GUI maps leak them over a game.
 * Nothing caps the handle table, every leaked handle stays usable and distinct, and the game plays on. */
TEST(wc3_leak_cleanup, leaked_locations_and_groups_keep_playing) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  location udg_first = null\n"
        "  location udg_last = null\n"
        "  group udg_gfirst = null\n"
        "  group udg_glast = null\n"
        "endglobals\n"
        "function LeakPoints takes nothing returns nothing\n"
        /* Allocate the first point separately. Testing i == 0 on every pass exhausted the
         * thread's operation budget before the group checks, obscuring the handle stress test. */
        "  local integer i = 1\n"
        "  set udg_first = Location(0.0, 0.0)\n"
        "  loop\n"
        "    exitwhen i >= 100000\n"
        "    set udg_last = Location(I2R(i), 0.0)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"
        "function LeakGroups takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= 10000\n"
        "    set udg_glast = CreateGroup()\n"
        "    if i == 0 then\n"
        "      set udg_gfirst = udg_glast\n"
        "    endif\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call LeakPoints()\n"
        "  call LeakGroups()\n"
        "  call BJassAssert(GetLocationX(udg_first) == 0.0 and GetLocationX(udg_last) == 99999.0, \"leaked points live\")\n"
        "  call BJassAssert(GetHandleId(udg_first) != GetHandleId(udg_last), \"leaked points have ids of their own\")\n"
        "  call BJassAssert(GetHandleId(udg_gfirst) != GetHandleId(udg_glast), \"leaked groups have ids of their own\")\n"
        "  call BJassAssert(GroupAddUnit(udg_glast, CreateUnit(Player(0), 'hfoo', 0, 0, 0)), \"group 10000 works\")\n"
        "endfunction\n"));
    lc_frames(LC_FRAMES_PER_S);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static uint32_t lc_effects(int model) {
    uint32_t n = 0;
    FOR_LOOP(i, globals.num_edicts) n += globals.edicts[i].inuse && globals.edicts[i].s.model == model;
    return n;
}

/* DestroyEffect(AddSpecialEffect(...)) in one line, the tutorial's way to show a one-shot effect without leaking it:
 * a model with Death plays it out, and a model without Death shows its initial sequence once. The five
 * effects kept in an array remain until the wait ends and are all reclaimed. */
TEST(wc3_leak_cleanup, effect_destroyed_at_once_plays_its_death_and_is_freed) {
    int dying, plain;

    reset_entities();
    setup_test_world();
    dying = G_RegisterModel("TestUI\\Models\\anim_projectile.mdx"); /* Stand, Birth, Death of 1 s each */
    plain = G_RegisterModel("TestUI\\Models\\anim_pulse.mdx"); /* Stand and Birth, no Death */
    T_ASSERT(dying > 0 && plain > 0);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  effect array udg_fx\n"
        "endglobals\n"
        "function DestroyAll takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= 5\n"
        "    call DestroyEffect(udg_fx[i])\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call DestroyTimer(GetExpiredTimer())\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  call DestroyEffect(AddSpecialEffect(\"TestUI\\\\Models\\\\anim_projectile.mdx\", 0.0, 0.0))\n"
        "  call DestroyEffect(AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 0.0, 0.0))\n"
        "  loop\n"
        "    exitwhen i >= 5\n"
        "    set udg_fx[i] = AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 64.0 * i, 0.0)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call TimerStart(CreateTimer(), 2.0, false, function DestroyAll)\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call BJassAssert(udg_fx[0] != null, \"the array still holds its (dead) effects\")\n"
        "endfunction\n"));
    T_EQ(lc_effects(dying), 1); /* playing its Death */
    T_EQ(lc_effects(plain), 6); /* one last playback and the five held effects */
    lc_frames(15);
    T_EQ(lc_effects(dying), 0);
    T_EQ(lc_effects(plain), 5);
    lc_frames(10);
    T_EQ(lc_effects(plain), 0);
    T_ASSERT(lc_call("Check"));
}
#endif
