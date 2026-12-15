#ifdef BZ_TESTS
/*
 * t_boolexpr_state.c — what a Condition()/Filter() boolexpr sees and leaves behind when the engine evaluates it
 * (jass_evaluateboolexpr): once per candidate in every GroupEnum native and EnumItemsInRect, and for each unit a
 * region enter or leave event's filter is asked about.
 *
 * A filter sees its candidate as GetFilterUnit(); a filter that enumerates again, a composite And/Or/Not, a ForGroup
 * inside a filter and a filter inside a ForGroup each see their own unit, and the outer one has its unit back when
 * the inner one returns. A runtime error inside a filter ends the thread, or the outermost synchronous call, or only
 * the filter when the filter's own call is the outermost, and leaves no filter unit, trigger unit, stack slot or
 * current unit behind on the state it ran on: the root state keeps working after hundreds of such errors. Before
 * filters ran on the caller's state, an error that unwound a synchronous call left currentunit at the candidate.
 *
 * Covered:
 *   Nested    — a filter enumerating through And(...) inside a filter; ForGroup inside a filter; a filter inside
 *               ForGroup and ForGroup inside ForGroup keep GetEnumUnit()
 *   Errors    — in a thread, in a synchronous call on the root state, in a region filter on the root state both
 *               inside a thread (300 times) and as the outermost call (300 times)
 *   Bench     — wc3_perf: 300 units through a filter; one evaluation alone (ms per 1000 calls = µs per call)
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

#define BOOLEXPR_REPEAT 300

/* Shared script head: three Player(0) footmen a, b, c and a Player(1) peasant d inside r, a filter that fails with a
 * runtime error, and Count, which counts a group with ForGroup. */
#define BOOLEXPR_HEAD \
    "globals\n" \
    "  unit a = null\n" \
    "  unit b = null\n" \
    "  unit c = null\n" \
    "  unit d = null\n" \
    "  rect r = null\n" \
    "  group all = null\n" \
    "  group inner = null\n" \
    "  integer counted = 0\n" \
    "  boolean after = false\n" \
    "endglobals\n" \
    "function CountEnum takes nothing returns nothing\n" \
    "  set counted = counted + 1\n" \
    "endfunction\n" \
    "function Count takes group g returns integer\n" \
    "  set counted = 0\n" \
    "  call ForGroup(g, function CountEnum)\n" \
    "  return counted\n" \
    "endfunction\n" \
    "function IsFootman takes nothing returns boolean\n" \
    "  return GetUnitTypeId(GetFilterUnit()) == 'hfoo'\n" \
    "endfunction\n" \
    "function Fails takes nothing returns boolean\n" \
    "  call BJassAssert(false, \"filter error\")\n" \
    "  return true\n" \
    "endfunction\n" \
    "function FailsNested takes nothing returns boolean\n" \
    "  call GroupEnumUnitsInRect(inner, r, Condition(function Fails))\n" \
    "  return true\n" \
    "endfunction\n" \
    "function Spawn takes nothing returns nothing\n" \
    "  set r = Rect(-100.0, -100.0, 400.0, 350.0)\n" \
    "  set all = CreateGroup()\n" \
    "  set inner = CreateGroup()\n" \
    "  set a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n" \
    "  set b = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n" \
    "  set c = CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0)\n" \
    "  set d = CreateUnit(Player(1), 'hpea', 300.0, 300.0, 0.0)\n" \
    "endfunction\n" \
    "function EnumFootmen takes nothing returns nothing\n" \
    "  call GroupEnumUnitsInRect(all, r, Condition(function IsFootman))\n" \
    "  call BJassAssert(Count(all) == 3, \"a later enumeration still filters\")\n" \
    "endfunction\n"

/* The root state holds no filter or trigger unit of a filter that has returned or been unwound. */
static void boolexpr_root_clean(void) {
    jassContext_t const *ctx = jass_getcontext(level.vm);
    T_NULL(ctx->filter_unit);
    T_NULL(ctx->unit);
    T_EQ(level.vm->num_stack, 0u);
    T_EQ(level.vm->eval_depth, 0u);
    T_EQ(level.vm->native_depth, 0u);
}

/* A filter enumerating through a composite, a ForGroup inside a filter, a filter and a ForGroup inside a ForGroup:
 * each sees its own unit, and the outer one has its own back when the inner one returns. */
TEST(wc3_boolexpr, nested_enumerations_keep_each_unit) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(BOOLEXPR_HEAD
        "globals\n"
        "  unit outer = null\n"
        "  unit outer_enum = null\n"
        "  integer inner_calls = 0\n"
        "  integer visited = 0\n"
        "endglobals\n"
        "function IsOuter takes nothing returns boolean\n"
        "  return GetFilterUnit() == outer\n"
        "endfunction\n"
        "function Inner takes nothing returns boolean\n"
        "  set inner_calls = inner_calls + 1\n"
        "  call BJassAssert(GetFilterUnit() != null, \"the nested filter has its own candidate\")\n"
        "  return GetFilterUnit() != outer\n"
        "endfunction\n"
        "function Outer takes nothing returns boolean\n"
        "  local unit me = GetFilterUnit()\n"
        "  set outer = me\n"
        "  call BJassAssert(GetTriggerUnit() == me, \"outside a trigger, GetTriggerUnit is the candidate\")\n"
        "  call GroupEnumUnitsInRect(inner, r, And(Condition(function IsFootman), Condition(function Inner)))\n"
        "  call BJassAssert(GetFilterUnit() == me, \"the candidate is back after a nested enumeration\")\n"
        "  call BJassAssert(not IsUnitInGroup(me, inner), \"the nested filter knew the outer candidate\")\n"
        "  call BJassAssert(Count(inner) >= 2, \"the nested enumeration kept the other footmen\")\n"
        "  call BJassAssert(GetFilterUnit() == me, \"the candidate is back after a ForGroup in the filter\")\n"
        "  return true\n"
        "endfunction\n"
        "function EnumFilter takes nothing returns boolean\n"
        "  call BJassAssert(GetEnumUnit() == outer_enum, \"a filter inside ForGroup keeps its GetEnumUnit\")\n"
        "  return GetFilterUnit() != outer_enum\n"
        "endfunction\n"
        "function InnerEach takes nothing returns nothing\n"
        "  call BJassAssert(GetEnumUnit() != outer_enum, \"a nested ForGroup has its own enum unit\")\n"
        "endfunction\n"
        "function OuterEach takes nothing returns nothing\n"
        "  local unit me = GetEnumUnit()\n"
        "  set outer_enum = me\n"
        "  call GroupEnumUnitsInRect(inner, r, Condition(function EnumFilter))\n"
        "  call BJassAssert(GetEnumUnit() == me, \"the enum unit is back after a filtered enumeration\")\n"
        "  call BJassAssert(Count(inner) == 3, \"the filter inside ForGroup kept the other three\")\n"
        "  call ForGroup(inner, function InnerEach)\n"
        "  call BJassAssert(GetEnumUnit() == me, \"the enum unit is back after a nested ForGroup\")\n"
        "  set visited = visited + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "  call GroupEnumUnitsInRect(all, r, And(Condition(function Outer), Condition(function IsOuter)))\n"
        "  call BJassAssert(Count(all) == 4, \"the composite's second operand saw the same candidate\")\n"
        "  call BJassAssert(inner_calls == 12, \"three footmen through the nested filter for each of four\")\n"
        "  call ForGroup(all, function OuterEach)\n"
        "  call BJassAssert(visited == 4, \"ForGroup visited every unit\")\n"
        "endfunction\n"));
    boolexpr_root_clean();
}

/* An error in a nested filter inside a thread ends the thread there, as it did when each filter ran on a copy of the
 * VM; the enumerations after it still filter. */
TEST(wc3_boolexpr, filter_error_ends_the_thread) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_error(BOOLEXPR_HEAD
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(not after, \"the error ended the thread at the enumeration\")\n"
        "  call EnumFootmen()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "  call GroupEnumUnitsInRect(all, r, Condition(function FailsNested))\n"
        "  set after = true\n"
        "endfunction\n", "assertion failed: filter error"));
    boolexpr_root_clean();
    jass_rterror_clear(level.vm);
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* An error in a nested filter of a synchronous call on the root state unwinds to that call; the root state and the
 * current unit are as they were, however often it happens. */
TEST(wc3_boolexpr, filter_error_in_a_synchronous_call) {
    edict_t *const saved_unit = currentunit;
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(BOOLEXPR_HEAD
        "function EnumFails takes nothing returns nothing\n"
        "  call GroupEnumUnitsInRect(all, r, Condition(function FailsNested))\n"
        "  set after = true\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(not after, \"the error ended the call at the enumeration\")\n"
        "  call EnumFootmen()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Spawn()\n"
        "endfunction\n"));
    FOR_LOOP(i, BOOLEXPR_REPEAT) {
        jass_callbyname(level.vm, "EnumFails", false);
        T_ASSERT(jass_rterror_pending(level.vm));
        T_STREQ(jass_rterror_message(level.vm), "assertion failed: filter error");
        jass_rterror_clear(level.vm);
        T_ASSERT(currentunit == saved_unit);
    }
    boolexpr_root_clean();
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* A region enter filter runs on the root state. An error in a filter it enumerates through ends the thread that moved
 * the unit (SetUnitPosition) or, outside a thread, only the region filter; either way the root state keeps working. */
TEST(wc3_boolexpr, region_filter_error_leaves_the_root_state) {
    edict_t *mover = NULL;
    reset_entities();
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(BOOLEXPR_HEAD
        "globals\n"
        "  unit mover = null\n"
        "  integer region_calls = 0\n"
        "  integer entered = 0\n"
        "endglobals\n"
        "function RegionFilter takes nothing returns boolean\n"
        "  set region_calls = region_calls + 1\n"
        "  call GroupEnumUnitsInRect(inner, r, Condition(function FailsNested))\n"
        "  return true\n"
        "endfunction\n"
        "function OnEnter takes nothing returns nothing\n"
        "  set entered = entered + 1\n"
        "endfunction\n"
        "function MoveIn takes nothing returns nothing\n"
        "  call SetUnitPosition(mover, 100.0, 100.0)\n"
        "  call SetUnitPosition(mover, 250.0, 250.0)\n"
        "  set after = true\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(not after, \"the error ended the thread at SetUnitPosition\")\n"
        "  call BJassAssert(region_calls == 600, \"the region filter ran for every crossing\")\n"
        "  call BJassAssert(entered == 0, \"a failed filter lets no unit enter\")\n"
        "  call EnumFootmen()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local region g = CreateRegion()\n"
        "  call Spawn()\n"
        "  call RegionAddRect(g, Rect(200.0, 200.0, 280.0, 280.0))\n"
        "  call TriggerRegisterEnterRegion(t, g, Condition(function RegionFilter))\n"
        "  call TriggerAddAction(t, function OnEnter)\n"
        "  set mover = CreateUnit(Player(2), 'hpea', 100.0, 100.0, 0.0)\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->s.player == 2 && ent->class_id == MAKEFOURCC('h','p','e','a')) mover = ent;
    T_NOT_NULL(mover);
    FOR_LOOP(i, BOOLEXPR_REPEAT) {
        jass_callbyname(level.vm, "MoveIn", true);
        jass_runevents(level.vm);
        T_ASSERT(jass_rterror_pending(level.vm));
        jass_rterror_clear(level.vm);
    }
    boolexpr_root_clean();
    FOR_LOOP(i, BOOLEXPR_REPEAT) {
        vec2_t const outside = { 100.0f, 100.0f };
        mover->s.origin2 = (vec2_t){ 250.0f, 250.0f };
        G_UnitPositionChanged(mover, &outside);
        T_ASSERT(jass_rterror_pending(level.vm));
        jass_rterror_clear(level.vm);
    }
    boolexpr_root_clean();
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The per-candidate cost of a filter: one GroupEnumUnitsInRect over 300 footmen through a one-line filter. CreateUnit
 * spreads them as 1.29.2 does, each on two cells by two (unit-placement-cells.md), so the rect covers about 1100 units
 * square round the 480 by 160 they are asked for. */
TEST(wc3_perf, boolexpr_filter_enumeration) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  group g = null\n"
        "  rect r = null\n"
        "  integer counted = 0\n"
        "endglobals\n"
        "function IsFootman takes nothing returns boolean\n"
        "  return GetUnitTypeId(GetFilterUnit()) == 'hfoo'\n"
        "endfunction\n"
        "function EnumAll takes nothing returns nothing\n"
        "  call GroupEnumUnitsInRect(g, r, Condition(function IsFootman))\n"
        "endfunction\n"
        "function CountEnum takes nothing returns nothing\n"
        "  set counted = counted + 1\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call ForGroup(g, function CountEnum)\n"
        "  call BJassAssert(counted == 300, \"the filter kept every footman\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  set g = CreateGroup()\n"
        "  set r = Rect(-1024.0, -1024.0, 1536.0, 1280.0)\n"
        "  loop\n"
        "    exitwhen i == 300\n"
        "    call CreateUnit(Player(0), 'hfoo', 16.0 * (i - i / 30 * 30), 16.0 * (i / 30), 0.0)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    T_BENCH("GroupEnumUnitsInRect: 300 units through a filter", 200, jass_callbyname(level.vm, "EnumAll", false));
    jass_callbyname(level.vm, "Check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The evaluation's own cost without a native around it: one candidate through a filter that only returns true, on
 * the root state as a region filter runs. Each iteration is 1000 calls, so the ms it prints are µs per call. */
TEST(wc3_perf, boolexpr_evaluation_overhead) {
    edict_t *unit = NULL;
    uint32_t accepted = 0;
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function Yes takes nothing returns boolean\n"
        "  return true\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    jassFunc_t const *yes = jass_functionbyname(level.vm, "Yes");
    T_NOT_NULL(unit);
    T_NOT_NULL(yes);
    T_BENCH("1000 x jass_evaluateboolexpr, filter returns true", 20,
            FOR_LOOP(k, 1000) accepted += jass_evaluateboolexpr(level.vm, yes, unit));
    T_EQ(accepted, 20000);
    boolexpr_root_clean();
}

#endif /* BZ_TESTS */
