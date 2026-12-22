#ifdef BZ_TESTS
/*
 * t_jass_saved_handles.c - handles in variables and hashtable entries that a save lost or could not be loaded with
 * (jass_snapshot_writehandle, docs/games/warcraft-3/save-load.md). Each script checks itself after the load.
 */
#include "t_utils.h"
#include "../g_save.h"

static bool sh_over_a_save(cstring_t script, bool reforged) {
    cstring_t const path = Test_TempPath("wc3-jass-saved-handles.sav");
    reset_entities();
    setup_test_world();
    bool const started = reforged ? run_test_jass_reforged(script) : run_test_jass(script);
    if (!started || !WriteGame(path) || !ReadGame(path)) return false;
    jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_jass_saved_handles: %s\n", jass_rterror_message(level.vm));
    remove(path);
    return !jass_rterror_pending(level.vm);
}

/* A lightning bolt has no handle number, and its type was written as the variable's. */
TEST(wc3_jass_saved_handles, a_handle_variable_keeps_an_object_without_a_number) {
    T_ASSERT(sh_over_a_save(
        "globals\n  handle h = null\n  lightning bolt = null\n  handle state = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set bolt = AddLightning(\"CLPB\", false, 0.0, 0.0, 9.0, 9.0)\n  set h = bolt\n"
        "  set state = FOG_OF_WAR_FOGGED\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(h != null and h == bolt, \"the bolt\")\n"
        "  call BJassAssert(state == FOG_OF_WAR_FOGGED, \"the fog state\")\n"
        "endfunction\n", false));
}

/* The return bug of older maps puts any handle into a variable of any type. The load refused the save, as the location
 * is no unit, no rect and no function. */
TEST(wc3_jass_saved_handles, a_location_in_variables_of_other_types) {
    T_ASSERT(sh_over_a_save(
        "globals\n"
        "  unit u = null\n  rect r = null\n  boolexpr b = null\n  location l = null\n  integer id = 0\n"
        "endglobals\n"
        "function H2I takes handle h returns integer\n  return h\n  return 0\nendfunction\n"
        "function I2U takes integer i returns unit\n  return i\n  return null\nendfunction\n"
        "function I2R takes integer i returns rect\n  return i\n  return null\nendfunction\n"
        "function I2B takes integer i returns boolexpr\n  return i\n  return null\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  set l = Location(1.0, 2.0)\n  set id = H2I(l)\n"
        "  set u = I2U(id)\n  set r = I2R(id)\n  set b = I2B(id)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(GetLocationY(l) == 2.0, \"the location\")\n"
        "  call BJassAssert(H2I(l) == id and H2I(u) == id and H2I(r) == id and H2I(b) == id, \"all show its number\")\n"
        "  call BJassAssert(GetUnitTypeId(u) == 0, \"the unit variable names no unit\")\n"
        "endfunction\n", false));
}

/* What an event answers. Its widget is a unit, for which older maps have the return bug. Its id was the one enum that a
 * save lost. */
TEST(wc3_jass_saved_handles, a_trigger_s_widget_and_event_id) {
    T_ASSERT(sh_over_a_save(
        "globals\n  widget w = null\n  unit u = null\n  eventid e = null\nendglobals\n"
        "function H2I takes handle h returns integer\n  return h\n  return 0\nendfunction\n"
        "function W2U takes widget x returns unit\n  return x\n  return null\nendfunction\n"
        "function Dies takes nothing returns nothing\n"
        "  set w = GetTriggerWidget()\n  set u = W2U(w)\n  set e = GetTriggerEventId()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n  local unit x = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(t, x, EVENT_UNIT_DEATH)\n  call TriggerAddAction(t, function Dies)\n"
        "  call KillUnit(x)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(u != null and u == w and GetUnitTypeId(u) == 'Hpal', \"the dead hero\")\n"
        "  call BJassAssert(e == EVENT_UNIT_DEATH, \"the event's id\")\n"
        "endfunction\n", false));
}

/* No function has the name of what And, Or and Not make, for which the load refused the save. */
TEST(wc3_jass_saved_handles, a_composite_expression_does_not_refuse_the_load) {
    T_ASSERT(sh_over_a_save(
        "globals\n  boolexpr both = null\n  hashtable ht = null\n  integer n = 0\nendglobals\n"
        "function Yes takes nothing returns boolean\n  return true\nendfunction\n"
        "function No takes nothing returns boolean\n  return false\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  set n = 5\n  set ht = InitHashtable()\n"
        "  set both = And(Condition(function Yes), Not(Condition(function No)))\n"
        "  call SaveBooleanExprHandle(ht, 1, 1, Or(Condition(function Yes), Condition(function No)))\n"
        "  call SaveBooleanExprHandle(ht, 1, 2, Condition(function No))\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(n == 5 and LoadBooleanExprHandle(ht, 1, 2) == Condition(function No), \"the rest is there\")\n"
        "endfunction\n", false));
}

/* GetSpellAbility's and BlzGetUnitAbility's handle has only the ability's code. It loaded as null. */
TEST(wc3_jass_saved_handles, an_ability_stays) {
    T_ASSERT(sh_over_a_save(
        "globals\n  ability harvest = null\n  hashtable ht = null\nendglobals\n"
        "function Tip takes ability a returns string\n"
        "  return BlzGetAbilityStringLevelField(a, ABILITY_SLF_TOOLTIP_NORMAL_EXTENDED, 0)\nendfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(harvest != null and LoadAbilityHandle(ht, 1, 1) == harvest, \"one ability\")\n"
        "  call BJassAssert(Tip(harvest) == \"Gather resources from a Gold Mine or tree.\", \"with its data\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  set harvest = BlzGetUnitAbility(CreateUnit(Player(0), 'hpea', 64.0, 64.0, 0.0), 'Ahar')\n"
        "  call SaveAbilityHandle(ht, 1, 1, harvest)\n  call Verify()\n"
        "endfunction\n", true));
}
#endif
