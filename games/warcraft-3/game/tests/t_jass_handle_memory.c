#ifdef BZ_TESTS
/*
 * t_jass_handle_memory.c - a script that runs all game long takes no more memory the longer it runs (jassref_t.light,
 * docs/games/warcraft-3/leak-cleanup-idioms.md). Every handle a native gave the script left its record behind, so a
 * map with a busy timer grew by megabytes a second.
 */
#include "t_utils.h"

static int32_t jhm_live;
static handle_t (*jhm_alloc)(long size);
static void (*jhm_free)(handle_t memory);

static handle_t jhm_count_alloc(long size) { jhm_live++; return jhm_alloc(size); }
static void jhm_count_free(handle_t memory) {
    if (memory) jhm_live--;
    jhm_free(memory);
}

/* What is still allocated, after `count` more runs of Step as a trigger's action and as a call from another function. */
static int32_t jhm_after(uint32_t count) {
    FOR_LOOP(i, count) {
        jass_callbyname(level.vm, "Step", true);
        jass_runevents(level.vm);
        jass_callbyname(level.vm, "Step", false);
    }
    return jhm_live;
}

typedef struct { cstring_t name, step; } jhmCase_t;

static jhmCase_t const jhm_cases[] = {
    { "a player", "  call SetPlayerName(Player(1), \"a\")\n" },
    { "a player in a variable", "  set p = Player(1)\n" },
    { "a unit in a local set to null", "  local unit v = FirstOfGroup(g)\n  set v = null\n" },
    { "a unit in a local left as it is", "  local unit v = FirstOfGroup(g)\n" },
    { "a unit in an array", "  set us[3] = FirstOfGroup(g)\n" },
    { "a unit as an argument and a result", "  set u = Same(Same(FirstOfGroup(g)))\n" },
    { "no unit", "  set u = GetTriggerUnit()\n  set u = null\n" },
    { "a comparison", "  if FirstOfGroup(g) == u or GetTriggerUnit() != null then\n    set n = n + 1\n  endif\n" },
    { "the units of a group", "  call ForGroup(g, function Each)\n" },
    { "a filter", "  call GroupEnumUnitsInRange(g, 0.0, 0.0, 9999.0, Filter(function Kept))\n" },
    { "a location", "  local location l = Location(1.0, 2.0)\n  call RemoveLocation(l)\n  set l = null\n" },
    { "a location left as it is", "  set n = R2I(GetLocationX(Location(1.0, 2.0)))\n" },
    { "a group", "  local group h = CreateGroup()\n  call DestroyGroup(h)\n  set h = null\n" },
    { "a stored unit", "  call SaveUnitHandle(t, 1, 2, u)\n  set us[4] = LoadUnitHandle(t, 1, 2)\n" },
    { "each player's own value", "  if GetLocalPlayer() == Player(0) then\n    set us[5] = u\n  else\n"
      "    set us[5] = null\n  endif\n" },
    { "an enum value", "  call SetPlayerColor(Player(1), ConvertPlayerColor(3))\n" },
    { "a function's object", "  call DestroyBoolExpr(Condition(function Kept))\n" },
    { "a thread", "  call ExecuteFunc(\"Thread\")\n" },
    { "text", "  set s = SubString(I2S(n) + \"abc\", 1, 3) + GetPlayerName(Player(1))\n" },
};

TEST(wc3_jass_handle_memory, a_script_that_goes_on_takes_no_more_memory) {
    jhm_alloc = gi.MemAlloc, jhm_free = gi.MemFree;
    FOR_LOOP(i, sizeof(jhm_cases) / sizeof(*jhm_cases)) {
        jhmCase_t const *c = &jhm_cases[i];
        char script[4096];
        reset_entities();
        setup_test_world();
        snprintf(script, sizeof(script),
            "globals\n  player p\n  unit u\n  unit array us\n  group g\n  hashtable t\n  integer n = 0\n  string s\n"
            "endglobals\n"
            "function Same takes unit v returns unit\n  return v\nendfunction\n"
            "function Each takes nothing returns nothing\n  set u = GetEnumUnit()\nendfunction\n"
            "function Kept takes nothing returns boolean\n  return GetFilterUnit() != null\nendfunction\n"
            "function Thread takes nothing returns nothing\n  local unit v = FirstOfGroup(g)\n  set us[6] = v\nendfunction\n"
            "function Step takes nothing returns nothing\n%sendfunction\n"
            "function main takes nothing returns nothing\n"
            "  set u = CreateUnit(Player(0), 'hfoo', 128.0, 128.0, 0.0)\n"
            "  set g = CreateGroup()\n  call GroupAddUnit(g, u)\n  set t = InitHashtable()\n"
            "endfunction\n", c->step);
        gi.MemAlloc = jhm_count_alloc, gi.MemFree = jhm_count_free;
        bool const ran = run_test_jass(script);
        int32_t const warm = jhm_after(20), later = jhm_after(100);
        gi.MemAlloc = jhm_alloc, gi.MemFree = jhm_free;
        T_ASSERT(ran && !jass_rterror_pending(level.vm));
        if (warm != later) fprintf(stderr, "t_jass_handle_memory: %s: %d pieces left by 200 runs\n", c->name, later - warm);
        T_EQ(warm, later);
    }
}
#endif
