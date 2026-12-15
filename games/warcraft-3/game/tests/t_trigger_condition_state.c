#ifdef BZ_TESTS
/*
 * t_trigger_condition_state.c — what a trigger condition, a force filter and an AI integer callback see and leave
 * behind when the engine evaluates them (jass_evaluatetriggercontext, jass_evaluateplayerexpr,
 * jass_evaluateplayerinteger): every condition of a trigger that receives an event or TriggerEvaluate, each player
 * ForceEnumPlayers asks about, and each hero level-up of a computer player's AI.
 *
 * A condition sees its own trigger, trigger unit and trigger player; one that evaluates another trigger, enumerates a
 * group or filters a force has its own back when the inner one returns. A runtime error inside a condition or a force
 * filter ends the thread, or the outermost synchronous call, or only the condition when the engine evaluates it on
 * the root state outside both, and is reported on the root state; the root state keeps no trigger, unit, player,
 * stack slot or current unit of it, however often it happens. What a condition running on the root state adds to the
 * root stays there: a thread it starts with ExecuteFunc and the return-bug handle table of its first H2I.
 *
 * Before these ran on the caller's state, each evaluation copied the whole VM into a fresh allocation. An error that
 * unwound past a copy leaked it (80 KB; these tests left 1504 behind), and one that unwound a synchronous call left
 * currentunit at the condition's unit.
 *
 * Covered:
 *   Nested    — TriggerEvaluate, a group enumeration and a nested force filter inside a condition, from a death
 *               event on the root state and again inside the trigger's action thread
 *   Errors    — in a thread; in a synchronous call on the root state (300 times); in conditions the engine evaluates
 *               on the root state (300 death events); in AI integer callbacks (300 times)
 *   Root      — a thread started by ExecuteFunc and the first H2I inside a condition on the root state
 *   Bench     — wc3_perf: one trigger condition and one force filter evaluation alone (µs per call)
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../../jass/jstate.h"

bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);
void setup_test_world(void);
void reset_entities(void);
extern edict_t *currentunit;

#define CONDITION_REPEAT 300
#define CONDITION_PLAYERS 4  // players in Human slots; ForceEnumPlayers skips empty slots

/* Shared script head: three Player(0) footmen a, b, c and a Player(1) peasant d inside r, the trigger `failing` whose
 * condition fails with a runtime error, the conditions FailsNested (an enumeration, then TriggerEvaluate(failing))
 * and FailsInForce (a force filter that fails), and Count, which counts a group with ForGroup. */
#define CONDITION_HEAD \
    "globals\n" \
    "  unit a = null\n" \
    "  unit b = null\n" \
    "  unit c = null\n" \
    "  unit d = null\n" \
    "  rect r = null\n" \
    "  group g = null\n" \
    "  force f = null\n" \
    "  force inner_force = null\n" \
    "  trigger outer = null\n" \
    "  trigger inner = null\n" \
    "  trigger failing = null\n" \
    "  integer counted = 0\n" \
    "  boolean after = false\n" \
    "endglobals\n" \
    "function CountEnum takes nothing returns nothing\n" \
    "  set counted = counted + 1\n" \
    "endfunction\n" \
    "function Count takes group whichGroup returns integer\n" \
    "  set counted = 0\n" \
    "  call ForGroup(whichGroup, function CountEnum)\n" \
    "  return counted\n" \
    "endfunction\n" \
    "function Players takes force whichForce returns integer\n" \
    "  set counted = 0\n" \
    "  call ForForce(whichForce, function CountEnum)\n" \
    "  return counted\n" \
    "endfunction\n" \
    "function IsFootman takes nothing returns boolean\n" \
    "  return GetUnitTypeId(GetFilterUnit()) == 'hfoo'\n" \
    "endfunction\n" \
    "function Fails takes nothing returns boolean\n" \
    "  call BJassAssert(false, \"condition error\")\n" \
    "  return true\n" \
    "endfunction\n" \
    "function FailsNested takes nothing returns boolean\n" \
    "  call GroupEnumUnitsInRect(g, r, Condition(function IsFootman))\n" \
    "  return TriggerEvaluate(failing)\n" \
    "endfunction\n" \
    "function FailsInForce takes nothing returns boolean\n" \
    "  call ForceEnumPlayers(f, Condition(function Fails))\n" \
    "  return true\n" \
    "endfunction\n" \
    "function Spawn takes nothing returns nothing\n" \
    "  set r = Rect(-100.0, -100.0, 400.0, 350.0)\n" \
    "  set g = CreateGroup()\n" \
    "  set f = CreateForce()\n" \
    "  set inner_force = CreateForce()\n" \
    "  set a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n" \
    "  set b = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n" \
    "  set c = CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0)\n" \
    "  set d = CreateUnit(Player(1), 'hpea', 300.0, 300.0, 0.0)\n" \
    "  set outer = CreateTrigger()\n" \
    "  set inner = CreateTrigger()\n" \
    "  set failing = CreateTrigger()\n" \
    "  call TriggerAddCondition(failing, Condition(function Fails))\n" \
    "endfunction\n" \
    "function EnumFootmen takes nothing returns nothing\n" \
    "  call GroupEnumUnitsInRect(g, r, Condition(function IsFootman))\n" \
    "  call BJassAssert(Count(g) == 3, \"a later enumeration still filters\")\n" \
    "  call ForceClear(f)\n" \
    "  call ForceEnumPlayers(f, null)\n" \
    "  call BJassAssert(Players(f) == 4, \"a later force enumeration still sees every player\")\n" \
    "endfunction\n"

static mapPlayer_t condition_human = { .used = true, .playerType = kPlayerTypeHuman };

/* The test world with CONDITION_PLAYERS players in Human slots, for ForceEnumPlayers to ask about. */
static void condition_world(bool players) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, CONDITION_PLAYERS) game.clients[i].mapplayer = players ? &condition_human : NULL;
}

/* The root state holds no trigger, unit or player of a condition or filter that has returned or been unwound. */
static void condition_root_clean(void) {
    T_EQ(level.vm->num_stack, 0u);
    T_EQ(level.vm->eval_depth, 0u);
    T_EQ(level.vm->native_depth, 0u);
    jassContext_t const *ctx = jass_getcontext(level.vm);
    T_NULL(ctx->trigger);
    T_NULL(ctx->unit);
    T_NULL(ctx->filter_unit);
    T_NULL(ctx->playerState);
}

/* The Player(1) peasant d of CONDITION_HEAD. */
static edict_t *condition_peasant(void) {
    edict_t *found = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->s.player == 1 && ent->class_id == MAKEFOURCC('h','p','e','a')) found = ent;
    return found;
}

/* d dies, as far as the triggers are concerned: the engine evaluates outer's conditions on the root state. */
static void condition_death_event(edict_t *dying) {
    G_PublishEvent(dying, EVENT_PLAYER_UNIT_DEATH);
    G_RunEvents();
    jass_runevents(level.vm);
}

/* A condition that evaluates another trigger, enumerates a group and filters a force through a filter that filters a
 * force again: each sees its own trigger, unit and player, and the outer one has its own back when the inner one
 * returns. The engine evaluates it on the root state for a death event, then the action's thread evaluates it again. */
TEST(wc3_trigger_condition, nested_conditions_keep_each_context) {
    edict_t *dying;
    condition_world(true);
    T_ASSERT(run_test_jass(CONDITION_HEAD
        "globals\n"
        "  unit expected = null\n"
        "  player filter_outer = null\n"
        "  integer outer_calls = 0\n"
        "  integer inner_calls = 0\n"
        "  integer player_calls = 0\n"
        "  boolean acted = false\n"
        "endglobals\n"
        "function IsNotTriggerUnit takes nothing returns boolean\n"
        "  return GetFilterUnit() != GetTriggerUnit()\n"
        "endfunction\n"
        "function InnerPlayer takes nothing returns boolean\n"
        "  return GetFilterPlayer() != filter_outer\n"
        "endfunction\n"
        "function OuterPlayer takes nothing returns boolean\n"
        "  local player me = GetFilterPlayer()\n"
        "  set filter_outer = me\n"
        "  call ForceClear(inner_force)\n"
        "  call ForceEnumPlayers(inner_force, Condition(function InnerPlayer))\n"
        "  call BJassAssert(GetFilterPlayer() == me, \"the filter player is back after a nested force filter\")\n"
        "  call BJassAssert(not IsPlayerInForce(me, inner_force), \"the nested filter knew the outer player\")\n"
        "  call BJassAssert(Players(inner_force) == 3, \"the nested filter kept the other players\")\n"
        "  set player_calls = player_calls + 1\n"
        "  return true\n"
        "endfunction\n"
        "function InnerCondition takes nothing returns boolean\n"
        "  call BJassAssert(GetTriggeringTrigger() == inner, \"the nested condition sees its own trigger\")\n"
        "  call BJassAssert(GetTriggerUnit() == expected, \"TriggerEvaluate passes the caller's trigger unit\")\n"
        "  call GroupEnumUnitsInRect(g, r, Condition(function IsNotTriggerUnit))\n"
        "  call BJassAssert(Count(g) == 3, \"a filter in the nested condition sees its trigger unit\")\n"
        "  set inner_calls = inner_calls + 1\n"
        "  return true\n"
        "endfunction\n"
        "function OuterCondition takes nothing returns boolean\n"
        "  local unit me = GetTriggerUnit()\n"
        "  local player p = GetTriggerPlayer()\n"
        "  call BJassAssert(me == d, \"the condition has the dying unit\")\n"
        "  call BJassAssert(p == Player(1), \"the condition has the dying unit's owner\")\n"
        "  call BJassAssert(GetTriggeringTrigger() == outer, \"the condition sees its trigger\")\n"
        "  set expected = me\n"
        "  call BJassAssert(TriggerEvaluate(inner), \"the nested condition passes\")\n"
        "  call BJassAssert(GetTriggeringTrigger() == outer, \"the trigger is back after TriggerEvaluate\")\n"
        "  call BJassAssert(GetTriggerUnit() == me, \"the trigger unit is back after TriggerEvaluate\")\n"
        "  call BJassAssert(GetTriggerPlayer() == p, \"the trigger player is back after TriggerEvaluate\")\n"
        "  call GroupEnumUnitsInRect(g, r, Condition(function IsFootman))\n"
        "  call BJassAssert(Count(g) == 3, \"the enumeration in the condition filters\")\n"
        "  call BJassAssert(GetTriggerUnit() == me, \"the trigger unit is back after an enumeration\")\n"
        "  call ForceClear(f)\n"
        "  call ForceEnumPlayers(f, Condition(function OuterPlayer))\n"
        "  call BJassAssert(Players(f) == 4, \"the force filter kept every player\")\n"
        "  call BJassAssert(GetTriggerPlayer() == p, \"the trigger player is back after a force filter\")\n"
        "  set outer_calls = outer_calls + 1\n"
        "  return true\n"
        "endfunction\n"
        "function OuterAction takes nothing returns nothing\n"
        "  call BJassAssert(TriggerEvaluate(outer), \"the condition passes again in the action's thread\")\n"
        "  call BJassAssert(GetTriggeringTrigger() == outer, \"the thread's trigger is back\")\n"
        "  call BJassAssert(GetTriggerUnit() == d, \"the thread's trigger unit is back\")\n"
        "  set acted = true\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(acted, \"the trigger's action ran\")\n"
        "  call BJassAssert(outer_calls == 2, \"the condition ran on the event and in the thread\")\n"
        "  call BJassAssert(inner_calls == 2, \"the nested condition ran once per evaluation\")\n"
        "  call BJassAssert(player_calls == 8, \"four players through the force filter per evaluation\")\n"
        "  call EnumFootmen()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "  call TriggerRegisterPlayerUnitEvent(outer, Player(1), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddCondition(outer, Condition(function OuterCondition))\n"
        "  call TriggerAddAction(outer, function OuterAction)\n"
        "  call TriggerAddCondition(inner, Condition(function InnerCondition))\n"
        "endfunction\n"));
    T_NOT_NULL(dying = condition_peasant());
    condition_death_event(dying);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    condition_root_clean();
    jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    condition_world(false);
}

/* An error in a condition a thread evaluates ends the thread there, nested in another condition or in a force filter
 * of one; the enumerations after it still filter. */
TEST(wc3_trigger_condition, condition_error_ends_the_thread) {
    condition_world(true);
    T_ASSERT(run_test_jass_error(CONDITION_HEAD
        "function ForceFails takes nothing returns nothing\n"
        "  call TriggerEvaluate(inner)\n"
        "  set after = true\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(not after, \"the error ended the thread at TriggerEvaluate\")\n"
        "  call EnumFootmen()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "  call TriggerAddCondition(outer, Condition(function FailsNested))\n"
        "  call TriggerAddCondition(inner, Condition(function FailsInForce))\n"
        "  call TriggerEvaluate(outer)\n"
        "  set after = true\n"
        "endfunction\n", "assertion failed: condition error"));
    condition_root_clean();
    jass_rterror_clear(level.vm);
    jass_callbyname(level.vm, "ForceFails", true);
    jass_runevents(level.vm);
    T_ASSERT(jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    condition_root_clean();
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    condition_world(false);
}

/* An error in a nested condition or a force filter of a synchronous call on the root state unwinds to that call and
 * is reported there; the root state and the current unit are as they were, however often it happens. */
TEST(wc3_trigger_condition, condition_error_in_a_synchronous_call) {
    edict_t *const saved_unit = currentunit;
    edict_t *peasant;
    condition_world(true);
    T_ASSERT(run_test_jass(CONDITION_HEAD
        "function EvaluateFails takes nothing returns nothing\n"
        "  call TriggerEvaluate(outer)\n"
        "  set after = true\n"
        "endfunction\n"
        "function ForceFails takes nothing returns nothing\n"
        "  call ForceEnumPlayers(f, Condition(function FailsInForce))\n"
        "  set after = true\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(not after, \"the error ended each call\")\n"
        "  call EnumFootmen()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "  call TriggerAddCondition(outer, Condition(function FailsNested))\n"
        "endfunction\n"));
    T_NOT_NULL(peasant = condition_peasant());
    currentunit = peasant; /* whatever the engine had bound; the conditions here bind the root's (null) unit */
    FOR_LOOP(i, CONDITION_REPEAT) {
        jass_callbyname(level.vm, i & 1 ? "ForceFails" : "EvaluateFails", false);
        T_ASSERT(jass_rterror_pending(level.vm));
        T_STREQ(jass_rterror_message(level.vm), "assertion failed: condition error");
        jass_rterror_clear(level.vm);
        T_ASSERT(currentunit == peasant);
    }
    currentunit = saved_unit;
    condition_root_clean();
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    condition_world(false);
}

/* The engine evaluates an event's trigger conditions on the root state, outside any thread or call: an error there
 * ends only that evaluation, the trigger does not fire, and the error is reported, however often it happens. */
TEST(wc3_trigger_condition, condition_error_on_the_root_state) {
    edict_t *dying;
    condition_world(true);
    T_ASSERT(run_test_jass(CONDITION_HEAD
        "globals\n"
        "  integer fired = 0\n"
        "endglobals\n"
        "function OnDeath takes nothing returns nothing\n"
        "  set fired = fired + 1\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(fired == 0, \"a failed condition fires no action\")\n"
        "  call EnumFootmen()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "  call TriggerRegisterPlayerUnitEvent(outer, Player(1), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddCondition(outer, Condition(function FailsNested))\n"
        "  call TriggerAddAction(outer, function OnDeath)\n"
        "  call TriggerRegisterPlayerUnitEvent(inner, Player(1), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddCondition(inner, Condition(function FailsInForce))\n"
        "  call TriggerAddAction(inner, function OnDeath)\n"
        "endfunction\n"));
    T_NOT_NULL(dying = condition_peasant());
    FOR_LOOP(i, CONDITION_REPEAT) {
        condition_death_event(dying);
        T_ASSERT(jass_rterror_pending(level.vm));
        T_STREQ(jass_rterror_message(level.vm), "assertion failed: condition error");
        jass_rterror_clear(level.vm);
    }
    condition_root_clean();
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    condition_world(false);
}

/* What a condition on the root state adds to the root stays: the thread it starts with ExecuteFunc wakes after its
 * wait, still knowing the event's unit, and the handle table of its first H2I gives the handle back. */
TEST(wc3_trigger_condition, root_state_written_in_a_condition_stays) {
    edict_t *dying;
    condition_world(false);
    T_ASSERT(run_test_jass(CONDITION_HEAD
        "globals\n"
        "  integer group_id = 0\n"
        "  boolean slept = false\n"
        "  boolean woke = false\n"
        "endglobals\n"
        "function H2I takes handle h returns integer\n"
        "  return h\n"
        "  return 0\n"
        "endfunction\n"
        "function I2G takes integer i returns group\n"
        "  return i\n"
        "  return null\n"
        "endfunction\n"
        "function Sleeper takes nothing returns nothing\n"
        "  set slept = true\n"
        "  call TriggerSleepAction(0.0)\n"
        "  call BJassAssert(GetTriggerUnit() == d, \"the thread keeps the event's unit\")\n"
        "  set woke = true\n"
        "endfunction\n"
        "function StartsThread takes nothing returns boolean\n"
        "  set group_id = H2I(g)\n"
        "  call ExecuteFunc(\"Sleeper\")\n"
        "  return true\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(slept, \"the thread ran up to its wait\")\n"
        "  call BJassAssert(woke, \"the thread woke after its wait\")\n"
        "  call BJassAssert(group_id != 0 and I2G(group_id) == g, \"the return-bug table has the group\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "  call TriggerRegisterPlayerUnitEvent(outer, Player(1), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddCondition(outer, Condition(function StartsThread))\n"
        "endfunction\n"));
    T_NOT_NULL(dying = condition_peasant());
    condition_death_event(dying);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    condition_root_clean();
    jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* A computer player's hero level-up asks its AI's callback for an ability (jass_evaluateplayerinteger): the callback
 * sees the AI's player, keeps it across a force filter, and an error in it is reported and leaves nothing behind. */
TEST(wc3_trigger_condition, ai_integer_callback_context_and_errors) {
    int32_t skill = -1;
    player_t *const ai = &game.clients[2].ps;
    condition_world(true);
    T_ASSERT(run_test_jass(CONDITION_HEAD
        "function IsOther takes nothing returns boolean\n"
        "  return GetFilterPlayer() != Player(2)\n"
        "endfunction\n"
        "function HeroSkill takes nothing returns integer\n"
        "  local player me = GetTriggerPlayer()\n"
        "  call ForceClear(f)\n"
        "  call ForceEnumPlayers(f, Condition(function IsOther))\n"
        "  call BJassAssert(Players(f) == 3, \"the force filter saw each player\")\n"
        "  call BJassAssert(GetTriggerPlayer() == me, \"the AI's player is back after a force filter\")\n"
        "  return 100 + GetPlayerId(me)\n"
        "endfunction\n"
        "function SkillFails takes nothing returns integer\n"
        "  call ForceEnumPlayers(f, Condition(function Fails))\n"
        "  return 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "endfunction\n"));
    T_ASSERT(jass_evaluateplayerinteger(level.vm, jass_functionbyname(level.vm, "HeroSkill"), ai, &skill));
    T_EQ(skill, 102);
    T_ASSERT(!jass_rterror_pending(level.vm));
    FOR_LOOP(i, CONDITION_REPEAT) {
        T_ASSERT(!jass_evaluateplayerinteger(level.vm, jass_functionbyname(level.vm, "SkillFails"), ai, &skill));
        T_EQ(skill, 0);
        T_ASSERT(jass_rterror_pending(level.vm));
        jass_rterror_clear(level.vm);
    }
    condition_root_clean();
    T_ASSERT(jass_evaluateplayerinteger(level.vm, jass_functionbyname(level.vm, "HeroSkill"), ai, &skill));
    T_EQ(skill, 102);
    condition_world(false);
}

/* One trigger condition and one force filter evaluation alone, on the root state as the engine evaluates an event's
 * conditions: each iteration is 1000 calls, so the ms it prints are µs per call. */
TEST(wc3_perf, trigger_condition_evaluation_overhead) {
    edict_t *unit = NULL;
    trigger_t *trigger = NULL;
    uint32_t passed = 0;
    condition_world(false);
    T_ASSERT(run_test_jass(
        "function Yes takes nothing returns boolean\n"
        "  return true\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerAddCondition(t, Condition(function Yes))\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "endfunction\n"));
    jassFunc_t const *yes = jass_functionbyname(level.vm, "Yes");
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    FOR_LOOP(i, level.num_triggers)
        if (level.triggers[i].conditions && level.triggers[i].conditions->expr == yes) trigger = &level.triggers[i];
    T_NOT_NULL(unit);
    T_NOT_NULL(trigger);
    T_BENCH("1000 x jass_evaluatetrigger, one condition returns true", 20,
            FOR_LOOP(k, 1000) passed += jass_evaluatetrigger(level.vm, trigger, unit));
    T_EQ(passed, 20000);
    passed = 0;
    T_BENCH("1000 x jass_evaluateplayerexpr, filter returns true", 20,
            FOR_LOOP(k, 1000) passed += jass_evaluateplayerexpr(level.vm, yes, &game.clients[0].ps));
    T_EQ(passed, 20000);
    condition_root_clean();
}

#endif /* BZ_TESTS */
