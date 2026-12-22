#ifdef BZ_TESTS
/*
 * t_handle_reuse.c - when 1.29.2 gives a handle number to another object (#2897, docs/games/warcraft-3/
 * handle-numbers.md): one count per number, the object's own and one for each variable, argument, array element and
 * hashtable entry set to it. The probes are handle-reuse, -when, -globals and -events in tools/parity/probes/. Ours never
 * used a number again, so Random Farm TD, which compares one with a constant, faded to black for good.
 */
#include "t_utils.h"
#include "../g_save.h"
#include "script/handle_ids.h"

/* Note keeps the numbers of a case's objects, Back tells which of them the next objects got, as their place in the
 * notes ("?" for a number nobody noted), and When adds that to `log` when any came back. */
#define HR_GLOBALS \
    "globals\n" \
    "  location array keep\n" \
    "  integer keeps = 0\n" \
    "  integer array id\n" \
    "  integer notes = 0\n" \
    "  integer top = 0\n" \
    "  string log = \"\"\n"
#define HR_HELPERS \
    "endglobals\n" \
    "function Next takes nothing returns integer\n" \
    "  set keep[keeps] = Location(0.0, 0.0)\n" \
    "  set keeps = keeps + 1\n" \
    "  return GetHandleId(keep[keeps - 1])\n" \
    "endfunction\n" \
    "function Note takes integer n returns nothing\n" \
    "  set notes = notes + 1\n" \
    "  set id[notes] = n\n" \
    "  if n > top then\n" \
    "    set top = n\n" \
    "  endif\n" \
    "endfunction\n" \
    "function Back takes nothing returns string\n" \
    "  local string s = \"\"\n" \
    "  local integer n\n" \
    "  local integer i\n" \
    "  loop\n" \
    "    set n = Next()\n" \
    "    exitwhen n > top\n" \
    "    set i = 1\n" \
    "    loop\n" \
    "      exitwhen i > notes or id[i] == n\n" \
    "      set i = i + 1\n" \
    "    endloop\n" \
    "    if i > notes then\n" \
    "      set s = s + \" ?\"\n" \
    "    else\n" \
    "      set s = s + \" \" + I2S(i)\n" \
    "    endif\n" \
    "  endloop\n" \
    "  set top = n\n" \
    "  return s\n" \
    "endfunction\n" \
    "function When takes string name returns nothing\n" \
    "  local string s = Back()\n" \
    "  if s != \"\" then\n" \
    "    set log = log + name + s + \";\"\n" \
    "  endif\n" \
    "endfunction\n"

/* A case runs in main, on a step of the clock. `then` runs 12 ms later, when what the case destroyed has lost its own
 * count. `want` is what came back at which moment: "now" in the same thread, "early" at 4 ms, "step" at 5 ms, "then"
 * right after `then`, "after" at the next step and "late" at the second step after 5 s. */
typedef struct {
    cstring_t name, globals, functions, now, then, want;
} reuseCase_t;

static void hr_frames(uint32_t count) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static bool hr_ok(cstring_t name) {
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_handle_reuse %s: %s\n", name, jass_rterror_message(level.vm));
    return false;
}

static bool hr_start(cstring_t globals_text, cstring_t functions) {
    static char script[16384];
    reset_entities();
    setup_test_world();
    int const size = snprintf(script, sizeof(script), HR_GLOBALS "%s" HR_HELPERS "%s", globals_text, functions);
    T_ASSERT(size > 0 && (size_t)size < sizeof(script));
    return run_test_jass(script);
}

static bool hr_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    return hr_ok(function);
}

static bool hr_case(reuseCase_t const *c) {
    static char functions[8192];
    int const size = snprintf(functions, sizeof(functions),
        "%s"
        "function Early takes nothing returns nothing\n  call When(\"early\")\nendfunction\n"
        "function Step takes nothing returns nothing\n  call When(\"step\")\nendfunction\n"
        "function After takes nothing returns nothing\n  call When(\"after\")\nendfunction\n"
        "function Late takes nothing returns nothing\n  call When(\"late\")\nendfunction\n"
        "function Now takes nothing returns nothing\n%sendfunction\n"
        "function Then takes nothing returns nothing\n%sendfunction\n"
        "function ThenRun takes nothing returns nothing\n  call Then()\n  call When(\"then\")\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.004, false, function Early)\n"
        "  call TimerStart(CreateTimer(), 0.005, false, function Step)\n"
        "  call TimerStart(CreateTimer(), 0.012, false, function ThenRun)\n"
        "  call TimerStart(CreateTimer(), 0.015, false, function After)\n"
        "  call TimerStart(CreateTimer(), 5.01, false, function Late)\n"
        "  set top = Next()\n"
        "  call Now()\n"
        "  call When(\"now\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(log == \"%s\", \"%s: \" + log)\n"
        "endfunction\n",
        c->functions ? c->functions : "", c->now, c->then ? c->then : "", c->want, c->name);
    T_ASSERT(size > 0 && (size_t)size < sizeof(functions));
    if (!hr_start(c->globals ? c->globals : "", functions) || !hr_ok(c->name)) return false;
    hr_frames(51);
    return hr_ok(c->name) && hr_call("Verify");
}

#define HR_CASES(ROWS) FOR_LOOP(i, sizeof(ROWS) / sizeof(*(ROWS))) T_ASSERT(hr_case((ROWS) + i))

/* handle-reuse.j: the object's own count goes at the next 5 ms step after its destroy call, and the number is free once
 * no variable is set to it. The last number freed is the first one given. */
TEST(wc3_handle_reuse, a_destroyed_object_nobody_names_gives_its_number_to_the_next) {
    static reuseCase_t const rows[] = {
        { "location", NULL, NULL,
          "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n"
          "  call RemoveLocation(l)\n  set l = null\n", NULL, "step 1;" },
        { "expression", NULL, NULL, "  call Note(top + 1)\n  call RemoveLocation(Location(0.0, 0.0))\n", NULL, "step 1;" },
        { "order", NULL, NULL,
          "  local location a = Location(0.0, 0.0)\n  local location b = Location(0.0, 0.0)\n"
          "  local location c = Location(0.0, 0.0)\n"
          "  call Note(GetHandleId(a))\n  call Note(GetHandleId(b))\n  call Note(GetHandleId(c))\n"
          "  call RemoveLocation(a)\n  call RemoveLocation(b)\n  call RemoveLocation(c)\n"
          "  set c = null\n  set b = null\n  set a = null\n", NULL, "step 3 2 1;" },
        { "destroyed twice", NULL, NULL,
          "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n"
          "  call RemoveLocation(l)\n  call RemoveLocation(l)\n  set l = null\n", NULL, "step 1;" },
        { "nulled later", "  location l = null\n", NULL,
          "  set l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n  call RemoveLocation(l)\n",
          "  set l = null\n", "then 1;" },
        { "overwritten later", "  location l = null\n", NULL,
          "  set l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n  call RemoveLocation(l)\n",
          "  set l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n", "then 1;" },
        { "set to itself", "  location l = null\n", NULL,
          "  set l = Location(0.0, 0.0)\n  set l = l\n  call Note(GetHandleId(l))\n"
          "  call RemoveLocation(l)\n  set l = null\n", NULL, "step 1;" },
        { "a handle variable", "  handle h = null\n", NULL,
          "  local location l = Location(0.0, 0.0)\n  set h = l\n  call Note(GetHandleId(l))\n"
          "  call RemoveLocation(l)\n  set l = null\n", "  set h = null\n", "then 1;" },
        { "not destroyed", NULL, NULL,
          "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n  set l = null\n", NULL, "" },
    };
    HR_CASES(rows);
}

/* A local keeps its count for ever unless it is set to null, also through `return`. An argument gives its own back. */
TEST(wc3_handle_reuse, a_local_that_is_not_nulled_keeps_the_number) {
    static cstring_t const functions =
        "function Take takes location p returns nothing\n  call RemoveLocation(p)\nendfunction\n"
        "function TakeSet takes location p returns nothing\n"
        "  call RemoveLocation(p)\n  set p = Location(0.0, 0.0)\n  call Note(GetHandleId(p))\n"
        "  call RemoveLocation(p)\nendfunction\n"
        "function Local takes nothing returns location\n"
        "  local location l = Location(0.0, 0.0)\n  return l\nendfunction\n"
        "function Plain takes nothing returns location\n  return Location(0.0, 0.0)\nendfunction\n"
        "function Twice takes location p returns location\n  call Note(GetHandleId(p))\n  return p\nendfunction\n";
    static reuseCase_t const rows[] = {
        { "local kept", NULL, functions,
          "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n  call RemoveLocation(l)\n", NULL, "" },
        { "argument", NULL, functions, "  call Note(top + 1)\n  call Take(Location(0.0, 0.0))\n", NULL, "step 1;" },
        { "argument set again", NULL, functions,
          "  call Note(top + 1)\n  call TakeSet(Location(0.0, 0.0))\n", NULL, "step 2 1;" },
        { "argument handed on", NULL, functions,
          "  call RemoveLocation(Twice(Twice(Location(0.0, 0.0))))\n", NULL, "step 1;" },
        { "returned local", NULL, functions,
          "  call Note(top + 1)\n  call RemoveLocation(Local())\n", NULL, "" },
        { "returned value", NULL, functions,
          "  call Note(top + 1)\n  call RemoveLocation(Plain())\n", NULL, "step 1;" },
        { "local array", NULL, functions,
          "  local location array a\n  set a[3] = Location(0.0, 0.0)\n  call Note(GetHandleId(a[3]))\n"
          "  call RemoveLocation(a[3])\n", NULL, "" },
        { "local array nulled", NULL, functions,
          "  local location array a\n  set a[3] = Location(0.0, 0.0)\n  call Note(GetHandleId(a[3]))\n"
          "  call RemoveLocation(a[3])\n  set a[3] = null\n", NULL, "step 1;" },
        { "global array nulled", "  location array a\n", functions,
          "  set a[3] = Location(0.0, 0.0)\n  call Note(GetHandleId(a[3]))\n"
          "  call RemoveLocation(a[3])\n  set a[3] = null\n", NULL, "step 1;" },
        { "local in a thread", NULL,
          "function Thread takes nothing returns nothing\n"
          "  local location kept = Location(0.0, 0.0)\n  local location gone = Location(0.0, 0.0)\n"
          "  call Note(GetHandleId(kept))\n  call Note(GetHandleId(gone))\n"
          "  call RemoveLocation(kept)\n  call RemoveLocation(gone)\n  set gone = null\nendfunction\n",
          "  call ExecuteFunc(\"Thread\")\n", NULL, "step 2;" },
    };
    HR_CASES(rows);
}

/* Each destroy call gives up the count of its own object, a trigger's also of its events and conditions and a dialog's of
 * its buttons. DestroyCondition, DestroyFilter, TriggerClearActions and a destroyed trigger's actions give up none. */
TEST(wc3_handle_reuse, every_destroy_call_gives_up_its_own_count) {
    static cstring_t const functions =
        "function Nop takes nothing returns nothing\nendfunction\n"
        "function Yes takes nothing returns boolean\n  return true\nendfunction\n"
        "function Yes2 takes nothing returns boolean\n  return true\nendfunction\n"
        "function Yes3 takes nothing returns boolean\n  return true\nendfunction\n";
    static reuseCase_t const rows[] = {
        { "timer", NULL, functions,
          "  local timer x = CreateTimer()\n  call Note(GetHandleId(x))\n  call TimerStart(x, 0.5, true, function Nop)\n"
          "  call DestroyTimer(x)\n  set x = null\n", NULL, "step 1;" },
        { "group", NULL, functions,
          "  local group x = CreateGroup()\n  call Note(GetHandleId(x))\n  call DestroyGroup(x)\n  set x = null\n",
          NULL, "step 1;" },
        { "force", NULL, functions,
          "  local force x = CreateForce()\n  call Note(GetHandleId(x))\n  call DestroyForce(x)\n  set x = null\n",
          NULL, "step 1;" },
        { "rect", NULL, functions,
          "  local rect x = Rect(0.0, 0.0, 9.0, 9.0)\n  call Note(GetHandleId(x))\n  call RemoveRect(x)\n  set x = null\n",
          NULL, "step 1;" },
        { "region", NULL, functions,
          "  local region x = CreateRegion()\n  call Note(GetHandleId(x))\n  call RemoveRegion(x)\n  set x = null\n",
          NULL, "step 1;" },
        { "trigger", NULL, functions,
          "  local trigger x = CreateTrigger()\n  call Note(GetHandleId(x))\n"
          "  call Note(GetHandleId(TriggerRegisterTimerEvent(x, 9.0, false)))\n"
          "  call Note(GetHandleId(TriggerAddAction(x, function Nop)))\n"
          "  call Note(GetHandleId(Condition(function Yes)))\n"
          "  call Note(GetHandleId(TriggerAddCondition(x, Condition(function Yes))))\n"
          "  call Note(GetHandleId(TriggerRegisterTimerEvent(x, 9.0, false)))\n"
          "  call DestroyTrigger(x)\n  call DestroyTrigger(x)\n  set x = null\n", NULL, "step 5 6 2 1;" },
        { "removed action", NULL, functions,
          "  local trigger x = CreateTrigger()\n  local triggeraction a = TriggerAddAction(x, function Nop)\n"
          "  call Note(GetHandleId(a))\n  call TriggerRemoveAction(x, a)\n  set a = null\n", NULL, "step 1;" },
        { "cleared actions", NULL, functions,
          "  local trigger x = CreateTrigger()\n  call Note(GetHandleId(TriggerAddAction(x, function Nop)))\n"
          "  call TriggerClearActions(x)\n", NULL, "" },
        { "removed condition", NULL, functions,
          "  local trigger x = CreateTrigger()\n  local boolexpr b = Condition(function Yes)\n"
          "  local triggercondition c = TriggerAddCondition(x, b)\n"
          "  call Note(GetHandleId(c))\n  call TriggerRemoveCondition(x, c)\n  set c = null\n", NULL, "step 1;" },
        { "cleared conditions", NULL, functions,
          "  local trigger x = CreateTrigger()\n  local boolexpr b = Condition(function Yes)\n"
          "  call Note(GetHandleId(TriggerAddCondition(x, b)))\n  call Note(GetHandleId(TriggerAddCondition(x, b)))\n"
          "  call TriggerClearConditions(x)\n", NULL, "step 2 1;" },
        { "boolexpr", NULL, functions,
          "  call Note(top + 1)\n  call DestroyBoolExpr(Condition(function Yes))\n"
          "  call Note(top + 1)\n  call DestroyCondition(Condition(function Yes2))\n"
          "  call Note(top + 1)\n  call DestroyFilter(Filter(function Yes3))\n", NULL, "step 1;" },
        { "dialog", NULL, functions,
          "  local dialog x = DialogCreate()\n  call Note(GetHandleId(x))\n"
          "  call Note(GetHandleId(DialogAddButton(x, \"a\", 0)))\n  call Note(GetHandleId(DialogAddButton(x, \"b\", 0)))\n"
          "  call DialogDestroy(x)\n  set x = null\n", NULL, "step 1 3 2;" },
        { "cleared dialog", NULL, functions,
          "  local dialog x = DialogCreate()\n  call Note(GetHandleId(x))\n"
          "  call Note(GetHandleId(DialogAddButton(x, \"a\", 0)))\n  call Note(GetHandleId(DialogAddButton(x, \"b\", 0)))\n"
          "  call DialogClear(x)\n  set x = null\n", NULL, "step 3 2;" },
        { "quest", NULL, functions,
          "  local quest x = CreateQuest()\n  call Note(GetHandleId(x))\n"
          "  call Note(GetHandleId(QuestCreateItem(x)))\n  call DestroyQuest(x)\n  set x = null\n", NULL, "step 2;" },
        { "leaderboard", NULL, functions,
          "  local leaderboard x = CreateLeaderboard()\n  call Note(GetHandleId(x))\n"
          "  call DestroyLeaderboard(x)\n  set x = null\n", NULL, "step 1;" },
        { "multiboard", NULL, functions,
          "  local multiboard x = CreateMultiboard()\n  local multiboarditem i\n  call Note(GetHandleId(x))\n"
          "  call MultiboardSetRowCount(x, 1)\n  call MultiboardSetColumnCount(x, 1)\n"
          "  set i = MultiboardGetItem(x, 0, 0)\n  call Note(GetHandleId(i))\n  call MultiboardReleaseItem(i)\n"
          "  set i = null\n  call DestroyMultiboard(x)\n  set x = null\n", NULL, "step 1 2;" },
        { "timer dialog", NULL, functions,
          "  local timerdialog x = CreateTimerDialog(CreateTimer())\n  call Note(GetHandleId(x))\n"
          "  call DestroyTimerDialog(x)\n  set x = null\n", NULL, "step 1;" },
        { "fog modifier", NULL, functions,
          "  local fogmodifier x = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, 0.0, 128.0, true, false)\n"
          "  call Note(GetHandleId(x))\n  call DestroyFogModifier(x)\n  set x = null\n", NULL, "step 1;" },
        { "defeat condition", NULL, functions,
          "  local defeatcondition x = CreateDefeatCondition()\n  call Note(GetHandleId(x))\n"
          "  call DestroyDefeatCondition(x)\n  set x = null\n", NULL, "step 1;" },
        { "pools", NULL, functions,
          "  local itempool x = CreateItemPool()\n  local unitpool y = CreateUnitPool()\n"
          "  call Note(GetHandleId(x))\n  call Note(GetHandleId(y))\n"
          "  call DestroyItemPool(x)\n  call DestroyUnitPool(y)\n  set x = null\n  set y = null\n", NULL, "step 2 1;" },
        { "hashtable", NULL, functions,
          "  local hashtable x = InitHashtable()\n  call Note(GetHandleId(x))\n"
          "  call FlushParentHashtable(x)\n  set x = null\n", NULL, "step 1;" },
        { "item and tree", NULL, functions,
          "  local item x = CreateItem('ratf', 0.0, 0.0)\n"
          "  local destructable y = CreateDestructable('B0HR', 256.0, 256.0, 0.0, 1.0, 0)\n"
          "  call Note(GetHandleId(x))\n  call Note(GetHandleId(y))\n"
          "  call RemoveItem(x)\n  call RemoveDestructable(y)\n  set x = null\n  set y = null\n", NULL, "step 2 1;" },
        { "effect", NULL, functions,
          "  local effect x = AddSpecialEffect(\"none.mdl\", 0.0, 0.0)\n  call Note(GetHandleId(x))\n"
          "  call DestroyEffect(x)\n  set x = null\n", NULL, "late 1;" },
    };
    slkTestData_t *const trees = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"radius\"\n"
        "C;Y2;X1;K\"B0HR\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\nC;Y2;X5;K16\n"
        "E\n");
    slkTestData_t *const stock = G_SetSLKRows("DestructableData", trees);
    HR_CASES(rows);
    reset_entities(); /* before its data goes */
    G_SetSLKRows("DestructableData", stock);
    free_slk_rows(trees);
}

/* handle-reuse-when.j "mixed": what one thread destroys comes back last first, but its units' numbers come free after
 * all others, and a removed carrier's items just before it. Later only are the events and conditions of its triggers
 * (hashtable-ended.j "number of the"). A unit in a group or an event is not held by them. */
TEST(wc3_handle_reuse, removed_units_come_free_after_everything_else) {
    static reuseCase_t const rows[] = {
        { "triggers around units and points", "  trigger held = null\n",
          "function Yes takes nothing returns boolean\n  return true\nendfunction\n"
          "function EndTrigger takes boolean keep returns nothing\n"
          "  local trigger x = CreateTrigger()\n  call Note(GetHandleId(x))\n"
          "  call Note(GetHandleId(TriggerRegisterTimerEvent(x, 9.0, false)))\n"
          "  call Note(GetHandleId(TriggerAddCondition(x, Condition(function Yes))))\n"
          "  if keep then\n    set held = x\n  endif\n"
          "  call DestroyTrigger(x)\n  set x = null\nendfunction\n"
          "function EndPoint takes nothing returns nothing\n"
          "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n  call RemoveLocation(l)\n"
          "  set l = null\nendfunction\n"
          "function EndHero takes nothing returns nothing\n"
          "  local unit u = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n  local item i = UnitAddItemById(u, 'ratf')\n"
          "  call Note(GetHandleId(u))\n  call Note(GetHandleId(i))\n"
          "  call RemoveUnit(u)\n  set u = null\n  set i = null\nendfunction\n",
          "  call EndTrigger(false)\n  call EndPoint()\n"                               /* 1 2 3, 4 */
          "  call EndHero()\n  call EndHero()\n"                                        /* 5 6, 7 8 */
          "  call EndTrigger(true)\n  call EndPoint()\n", NULL,                         /* 9 10 11, 12 */
          "step 11 10 3 2 7 8 5 6 12 4 1;" },
        { "unit between", NULL, NULL,
          "  local location a = Location(0.0, 0.0)\n  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
          "  local group g = CreateGroup()\n"
          "  call Note(GetHandleId(a))\n  call Note(GetHandleId(u))\n  call Note(GetHandleId(g))\n"
          "  call RemoveLocation(a)\n  call RemoveUnit(u)\n  call DestroyGroup(g)\n"
          "  set a = null\n  set u = null\n  set g = null\n", NULL, "step 2 3 1;" },
        { "unit with an item", NULL, NULL,
          "  local unit u = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n  local item i = CreateItem('ratf', 0.0, 0.0)\n"
          "  call Note(GetHandleId(u))\n  call Note(GetHandleId(i))\n"
          "  call BJassAssert(UnitAddItem(u, i), \"the hero carries it\")\n"
          "  call RemoveUnit(u)\n  set u = null\n  set i = null\n", NULL, "step 1 2;" },
        { "unit in a group and an event", "  group g = null\n  trigger t = null\n", NULL,
          "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n  set g = CreateGroup()\n"
          "  set t = CreateTrigger()\n  call Note(GetHandleId(u))\n  call GroupAddUnit(g, u)\n"
          "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DEATH)\n  call RemoveUnit(u)\n  set u = null\n",
          NULL, "step 1;" },
        { "unit nobody named", NULL, NULL,
          "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n  call Note(GetHandleId(u))\n"
          "  call RemoveUnit(u)\n", NULL, "" },
    };
    HR_CASES(rows);
}

/* A hashtable entry counts like a variable, also when it already loads as null (t_hashtable_entries.c). Its number is
 * free at once when the entry goes and nothing else has it. A flushed table's own number ("?") follows at the next
 * step, as `ht` got it from its initializer and does not count. */
TEST(wc3_handle_reuse, a_hashtable_entry_holds_the_number) {
    static cstring_t const globals_text = "  hashtable ht = InitHashtable()\n";
    static cstring_t const make =
        "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n"
        "  call SaveLocationHandle(ht, 1, 1, l)\n  call RemoveLocation(l)\n  set l = null\n";
    static reuseCase_t const rows[] = {
        { "kept", globals_text, NULL, make, NULL, "" },
        { "removed", globals_text, NULL, make, "  call RemoveSavedHandle(ht, 1, 1)\n", "then 1;" },
        { "overwritten", globals_text, NULL, make, "  call SaveLocationHandle(ht, 1, 1, keep[0])\n", "then 1;" },
        { "saved again", globals_text, NULL,
          "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n"
          "  call SaveLocationHandle(ht, 1, 1, l)\n  call SaveLocationHandle(ht, 1, 1, l)\n"
          "  call RemoveLocation(l)\n  set l = null\n", "  call RemoveSavedHandle(ht, 1, 1)\n", "then 1;" },
        { "child flushed", globals_text, NULL, make, "  call FlushChildHashtable(ht, 1)\n", "then 1;" },
        { "table flushed", globals_text, NULL, make, "  call FlushParentHashtable(ht)\n", "then 1;after ?;" },
        { "a timer", globals_text, NULL,
          "  local timer x = CreateTimer()\n  call Note(GetHandleId(x))\n  call SaveTimerHandle(ht, 1, 1, x)\n"
          "  call DestroyTimer(x)\n  set x = null\n",
          "  call BJassAssert(LoadTimerHandle(ht, 1, 1) == null, \"no entry gives a destroyed timer\")\n"
          "  call RemoveSavedHandle(ht, 1, 1)\n", "then 1;" },
    };
    HR_CASES(rows);
}

/* handle-reuse-globals.j: a global that its own initializer set is not counted, so setting it to something else takes
 * the living object's only count and its number is free at once. Random Farm TD's 1970 depends on
 * `timer bj_lastStartedTimer = CreateTimer()` in Blizzard.j, whose number its first timer event gets. */
TEST(wc3_handle_reuse, a_global_set_by_its_initializer_does_not_count) {
    static reuseCase_t const rows[] = {
        { "nulled", "  timer x = CreateTimer()\n", NULL,
          "  call Note(GetHandleId(x))\n  set x = null\n", NULL, "now 1;" },
        { "overwritten", "  timer x = CreateTimer()\n", NULL,
          "  call Note(GetHandleId(x))\n  set x = CreateTimer()\n  call Note(GetHandleId(x))\n"
          "  set x = CreateTimer()\n"
          "  call BJassAssert(GetHandleId(x) == id[1], \"the third timer gets the first one's\")\n", NULL, "" },
        { "copied", "  timer x = CreateTimer()\n  timer y = null\n", NULL,
          "  call Note(GetHandleId(x))\n  set y = x\n  set x = null\n", "  set y = null\n", "then 1;" },
        { "from another global", "  timer x = CreateTimer()\n  timer y = x\n", NULL,
          "  call Note(GetHandleId(x))\n  set x = null\n", "  set y = null\n", "now 1;" },
        { "set to itself", "  timer x = CreateTimer()\n", NULL,
          "  call Note(GetHandleId(x))\n  set x = x\n", NULL, "" },
        { "in a table", "  timer x = CreateTimer()\n  hashtable ht = InitHashtable()\n", NULL,
          "  call Note(GetHandleId(x))\n  call SaveTimerHandle(ht, 1, 1, x)\n  set x = null\n",
          "  call RemoveSavedHandle(ht, 1, 1)\n", "then 1;" },
        { "destroyed and kept", "  timer x = CreateTimer()\n", NULL,
          "  call Note(GetHandleId(x))\n  call DestroyTimer(x)\n", NULL, "step 1;" },
        { "destroyed and nulled", "  timer x = CreateTimer()\n", NULL,
          "  call Note(GetHandleId(x))\n  call DestroyTimer(x)\n  set x = null\n", NULL, "now 1;" },
        { "location", "  location x = Location(0.0, 0.0)\n", NULL,
          "  call Note(GetHandleId(x))\n  set x = null\n", NULL, "now 1;" },
        { "group", "  group x = CreateGroup()\n", NULL,
          "  call Note(GetHandleId(x))\n  set x = null\n", NULL, "now 1;" },
        { "force, rect and region",
          "  force x = CreateForce()\n  rect y = Rect(0.0, 0.0, 9.0, 9.0)\n  region z = CreateRegion()\n", NULL,
          "  call Note(GetHandleId(x))\n  call Note(GetHandleId(y))\n  call Note(GetHandleId(z))\n"
          "  set x = null\n  set y = null\n  set z = null\n", NULL, "now 3 2 1;" },
        { "trigger and hashtable", "  trigger x = CreateTrigger()\n  hashtable y = InitHashtable()\n", NULL,
          "  call Note(GetHandleId(x))\n  call Note(GetHandleId(y))\n  set x = null\n  set y = null\n", NULL, "now 2 1;" },
        { "Blizzard.j's last started timer", "  timer last = CreateTimer()\n  trigger t = CreateTrigger()\n",
          "function CreateTimerBJ takes boolean periodic, real timeout returns timer\n"
          "  set last = CreateTimer()\n  call TimerStart(last, timeout, periodic, null)\n  return last\nendfunction\n"
          "function RegisterBJ takes trigger trig, timer t returns event\n"
          "  return TriggerRegisterTimerExpireEvent(trig, t)\nendfunction\n",
          "  call Note(GetHandleId(last))\n"
          "  call BJassAssert(GetHandleId(RegisterBJ(t, CreateTimerBJ(false, 0.75))) == id[1], \"the event gets it\")\n",
          NULL, "" },
    };
    HR_CASES(rows);
}

/* handle-reuse-globals.j "live", "expired" and "entered": an object whose number was given away while it lived. A timer
 * never expires and a region is never entered any more. A trigger still runs, and it and a player get a new number when
 * the script sees them again. */
TEST(wc3_handle_reuse, a_living_object_without_its_number) {
    T_ASSERT(hr_start(
        "  timer x = CreateTimer()\n  timer y = CreateTimer()\n  region r = CreateRegion()\n"
        "  trigger t = CreateTrigger()\n  player p = Player(9)\n  integer ran = 0\n  integer fired = 0\n"
        "  integer entered = 0\n  trigger e = null\n  integer again = 0\n",
        "function Ran takes nothing returns nothing\n  set ran = ran + 1\nendfunction\n"
        "function Fired takes nothing returns nothing\n"
        "  set fired = fired + 1\n  set again = GetHandleId(GetTriggeringTrigger())\nendfunction\n"
        "function Entered takes nothing returns nothing\n  set entered = entered + 1\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local rect a = Rect(-64.0, -64.0, 64.0, 64.0)\n"
        "  set top = Next()\n"
        "  call Note(GetHandleId(x))\n  call Note(GetHandleId(y))\n  call Note(GetHandleId(r))\n"
        "  call Note(GetHandleId(t))\n  call Note(GetHandleId(p))\n"
        "  set e = CreateTrigger()\n  call TriggerRegisterTimerExpireEvent(e, y)\n  call TriggerAddAction(e, function Ran)\n"
        "  set e = CreateTrigger()\n  call RegionAddRect(r, a)\n  call TriggerRegisterEnterRegion(e, r, null)\n"
        "  call TriggerAddAction(e, function Entered)\n"
        "  call TriggerRegisterTimerEvent(t, 0.3, false)\n  call TriggerAddAction(t, function Fired)\n"
        "  call TimerStart(x, 0.3, false, function Ran)\n  call TimerStart(y, 0.3, true, null)\n"
        "  set top = Next()\n"
        "  set x = null\n  set y = null\n  set r = null\n  set t = null\n  set p = null\n"
        "  call BJassAssert(GetHandleId(Player(9)) == id[5], \"the player gets the last number freed, its own\")\n"
        "  set log = Back()\n"
        "  call BJassAssert(log == \" 4 3 2 1\", \"the others go to the next objects:\" + log)\n"
        "  call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(ran == 0, \"neither timer expires: \" + I2S(ran))\n"
        "  call BJassAssert(entered == 0, \"nobody enters the region: \" + I2S(entered))\n"
        "  call BJassAssert(fired == 1, \"the trigger still runs: \" + I2S(fired))\n"
        "  call BJassAssert(again > id[5], \"under a new number: \" + I2S(again - id[5]))\n"
        "endfunction\n"));
    hr_frames(12);
    T_ASSERT(hr_call("Verify"));
}

/* 1.29.2 also takes a count from the number's next owner when a global that named the last one is set to null
 * ("stale-null"). That breaks living objects at random, so ours lets such a value name nothing any more. */
TEST(wc3_handle_reuse, a_stale_global_does_not_touch_the_next_owner) {
    T_ASSERT(hr_start("  timer x = CreateTimer()\n  timer y = null\n  integer ran = 0\n",
        "function Ran takes nothing returns nothing\n  set ran = ran + 1\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Note(GetHandleId(x))\n  call DestroyTimer(x)\n"
        "endfunction\n"
        "function Owner takes nothing returns nothing\n"
        "  set y = CreateTimer()\n  call TimerStart(y, 0.1, false, function Ran)\n"
        "  call BJassAssert(GetHandleId(y) == id[1], \"the next timer has the number\")\n"
        "  call BJassAssert(GetHandleId(x) == id[1], \"the old value still shows it\")\n"
        "  call BJassAssert(x != y, \"but does not name the new timer\")\n"
        "  set x = null\n  set y = null\n"
        "  call BJassAssert(Next() != id[1], \"which keeps it\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(ran == 1, \"and expires\")\n"
        "endfunction\n"));
    hr_frames(1);
    T_ASSERT(hr_call("Owner"));
    hr_frames(2);
    T_ASSERT(hr_call("Verify"));
}

/* handle-reuse-globals.j "during-the-wait" and "after-the-wait": a thread keeps its trigger's number and its event's
 * trigger unit's until it ends, so also a thread the trigger's one started, but no other object of its event. */
TEST(wc3_handle_reuse, a_sleeping_thread_holds_its_trigger_and_its_unit) {
    T_ASSERT(hr_start(
        "  trigger t = null\n  unit u = null\n  string during = \"\"\n",
        "function Other takes nothing returns nothing\n  call TriggerSleepAction(1.0)\nendfunction\n"
        "function Waits takes nothing returns nothing\n"
        "  call DestroyTrigger(GetTriggeringTrigger())\n  call RemoveUnit(GetTriggerUnit())\n"
        "  call ExecuteFunc(\"Other\")\n  call TriggerSleepAction(0.5)\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  set t = CreateTrigger()\n  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call Note(GetHandleId(t))\n  call Note(GetHandleId(u))\n"
        "  call Note(GetHandleId(TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_ORDER)))\n"
        "  call TriggerAddAction(t, function Waits)\n"
        "  set top = Next()\n"
        "  call IssueImmediateOrder(u, \"stop\")\n"
        "  set t = null\n  set u = null\n"
        "endfunction\n"
        "function During takes nothing returns nothing\n"
        "  set log = Back()\n  call BJassAssert(log == \" 3\", \"only the event's number is free:\" + log)\n"
        "endfunction\n"
        "function Still takes nothing returns nothing\n"
        "  set log = Back()\n  call BJassAssert(log == \"\", \"the second thread holds them too:\" + log)\n"
        "endfunction\n"
        "function After takes nothing returns nothing\n"
        "  set log = Back()\n"
        "  call BJassAssert(log == \" 1 2\" or log == \" 2 1\", \"both are free when the last thread ended:\" + log)\n"
        "endfunction\n"));
    hr_frames(3);
    T_ASSERT(hr_call("During"));
    hr_frames(4);
    T_ASSERT(hr_call("Still"));
    hr_frames(6);
    T_ASSERT(hr_call("After"));
}

/* handle-reuse-events.j "corpses" and handle-reuse-when.j "dead-hero": a killed unit's number comes free when its corpse
 * goes, a hero's not when it has dissipated. */
TEST(wc3_handle_reuse, a_corpse_keeps_the_number_until_it_is_gone) {
    static UnitData_t const flesh = {
        .id = MAKEFOURCC('h','f','o','o'), .death = 0.5f, .deathType = UNIT_DEATH_TYPE_RAISE | UNIT_DEATH_TYPE_DECAY,
    };
    float const decay = game.constants.decayTime, bones = game.constants.boneDecayTime;
    T_ASSERT(hr_start("  unit u = null\n  unit h = null\n",
        "function main takes nothing returns nothing\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set h = CreateUnit(Player(0), 'Hpal', 200.0, 0.0, 0.0)\n"
        "  call Note(GetHandleId(u))\n  call Note(GetHandleId(h))\n"
        "endfunction\n"
        "function Kill takes nothing returns nothing\n"
        "  call KillUnit(u)\n  call KillUnit(h)\n  set u = null\n  set h = null\n"
        "endfunction\n"
        "function Lies takes nothing returns nothing\n"
        "  set log = Back()\n  call BJassAssert(log == \"\", \"the corpse keeps it:\" + log)\nendfunction\n"
        "function Gone takes nothing returns nothing\n"
        "  set log = Back()\n  call BJassAssert(log == \" 1\", \"only the footman's comes back:\" + log)\nendfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == flesh.id) ent->data.UnitData = &flesh;
    game.constants.decayTime = 1.0f, game.constants.boneDecayTime = 1.0f;
    T_ASSERT(hr_call("Kill"));
    hr_frames(20);
    T_ASSERT(hr_call("Lies"));
    hr_frames(60);
    T_ASSERT(hr_call("Gone"));
    game.constants.decayTime = decay, game.constants.boneDecayTime = bones;
}

/* Every machine makes its own object in a per-player call, under one number (jassLaneIds_t). It comes back once. */
TEST(wc3_handle_reuse, a_number_shared_by_every_player_comes_back_once) {
    static reuseCase_t const row = {
        "camera target", NULL, NULL,
        "  local location l = GetCameraTargetPositionLoc()\n  call Note(GetHandleId(l))\n"
        "  call RemoveLocation(l)\n  set l = null\n", NULL, "step 1;"
    };
    T_ASSERT(hr_case(&row));
}

/* A saved game continues with the same numbers: free ones, one that waits for its step, and one each that a variable, a
 * table entry, a sleeping thread and an effect's five seconds hold. */
TEST(wc3_handle_reuse, a_save_keeps_the_free_and_the_waiting_numbers) {
    cstring_t const path = Test_TempPath("wc3-handle-reuse.sav");
    T_ASSERT(hr_start(
        "  hashtable ht = null\n  location held = null\n  timer x = CreateTimer()\n  trigger t = null\n  string s = \"\"\n",
        "function Drop takes nothing returns nothing\n"
        "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n  call RemoveLocation(l)\n  set l = null\n"
        "endfunction\n"
        "function Waits takes nothing returns nothing\n"
        "  call DestroyTrigger(GetTriggeringTrigger())\n  call TriggerSleepAction(1.0)\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local timer y = CreateTimer()\n  local effect e = AddSpecialEffect(\"none.mdl\", 0.0, 0.0)\n"
        "  set ht = InitHashtable()\n"
        "  set held = Location(0.0, 0.0)\n  call Note(GetHandleId(held))\n"                       /* 1 */
        "  call Note(GetHandleId(y))\n  call SaveTimerHandle(ht, 1, 1, y)\n"                       /* 2 */
        "  call Note(GetHandleId(e))\n  call DestroyEffect(e)\n"                                   /* 3 */
        "  set t = CreateTrigger()\n  call Note(GetHandleId(t))\n"                                 /* 4 */
        "  call TriggerAddAction(t, function Waits)\n  call TriggerExecute(t)\n"
        "  call Drop()\n  call Drop()\n"                                                           /* 5 6 */
        "  call Note(GetHandleId(x))\n"                                                            /* 7 */
        "  call RemoveLocation(held)\n  call DestroyTimer(y)\n"
        "  set top = Next()\n"
        "  set y = null\n  set e = null\n  set t = null\n"
        "endfunction\n"
        "function Before takes nothing returns nothing\n"
        "  set x = null\n  call Drop()\n"                                                          /* 8 waits */
        "  call BJassAssert(id[8] == id[7], \"the living timer's number is given at once\")\n"
        "endfunction\n"
        "function Free takes nothing returns nothing\n"
        "  set s = Back()\n  call BJassAssert(s == \" 6 5\", \"the two free ones, last freed first:\" + s)\n"
        "endfunction\n"
        "function Step takes nothing returns nothing\n"
        "  set s = Back()\n  call BJassAssert(s == \" 7\", \"then the one that waited:\" + s)\n"
        "  set held = null\n  set s = Back()\n  call BJassAssert(s == \" 1\", \"the variable's:\" + s)\n"
        "  call RemoveSavedHandle(ht, 1, 1)\n  set s = Back()\n  call BJassAssert(s == \" 2\", \"the entry's:\" + s)\n"
        "endfunction\n"
        "function Thread takes nothing returns nothing\n"
        "  set s = Back()\n  call BJassAssert(s == \" 4\", \"the thread's when it ends:\" + s)\n"
        "endfunction\n"
        "function Effect takes nothing returns nothing\n"
        "  set s = Back()\n  call BJassAssert(s == \" 3\", \"the effect's after its five seconds:\" + s)\n"
        "endfunction\n"));
    hr_frames(1);
    T_ASSERT(hr_call("Before"));
    T_ASSERT(WriteGame(path));
    FOR_LOOP(i, 2) {
        T_ASSERT(ReadGame(path));
        T_ASSERT(hr_call("Free"));
        hr_frames(1);
        T_ASSERT(hr_call("Step"));
        hr_frames(12);
        T_ASSERT(hr_call("Thread"));
        hr_frames(40);
        T_ASSERT(hr_call("Effect"));
    }
    remove(path);
}

/* A number the engine took for an object it then gave up goes back, also when it was a freed one. */
TEST(wc3_handle_reuse, a_returned_number_is_the_next_one_again) {
    uint32_t id;
    T_ASSERT(hr_start("",
        "function main takes nothing returns nothing\n"
        "  local location l = Location(0.0, 0.0)\n  call Note(GetHandleId(l))\n  call RemoveLocation(l)\n  set l = null\n"
        "  call Next()\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  set log = Back()\n  call BJassAssert(log == \" 1\", \"it is given once:\" + log)\n"
        "endfunction\n"));
    hr_frames(1);
    uint32_t const last = level.last_jass_object_id;
    id = G_AllocJassObjectId(NULL);
    T_ASSERT(id < last);
    G_ReturnNewestJassObjectId(&id);
    T_EQ(id, 0u);
    T_EQ(level.last_jass_object_id, last);
    T_ASSERT(hr_call("Verify"));
}
#endif
