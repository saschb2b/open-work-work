#ifdef BZ_TESTS
/*
 * t_hashtable_entries.c - what a hashtable holds and gives back (jass/jtable.c, docs/games/warcraft-3/hashtables.md).
 * An entry holds its object as a variable does. Ours kept the bare pointer, so a point, a force or a rect that no
 * variable named any more was freed memory for the next load, and an entry of a removed unit never became null. The
 * probes are hashtable-entries.j and hashtable-ended.j in tools/parity/probes/.
 */
#include "t_utils.h"
#include "../g_save.h"

static bool he_ok(cstring_t name) {
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_hashtable_entries %s: %s\n", name, jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
    return false;
}

static bool he_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    return he_ok(function);
}

static bool he_start(cstring_t script) {
    reset_test_state(); /* a script of its own for each case */
    setup_test_world();
    return run_test_jass(script) && he_ok("main");
}

static void he_frames(uint32_t count) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static slkTestData_t *he_trees, *he_stock;

static void he_install_trees(void) {
    he_trees = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"radius\"\n"
        "C;Y2;X1;K\"B0HE\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\nC;Y2;X5;K16\n"
        "E\n");
    he_stock = G_SetSLKRows("DestructableData", he_trees);
}

static void he_remove_trees(void) {
    reset_entities(); /* before its data goes */
    G_SetSLKRows("DestructableData", he_stock);
    free_slk_rows(he_trees);
}

/* hashtable-entries.j: an entry alone keeps its object, whatever its type, with its number and what it knows. Also
 * across a save, where a point in an entry was lost. */
static char const he_only_entries[] =
    "globals\n"
    "  hashtable ht = null\n"
    "  integer array id\n"
    "endglobals\n"
    "function Nop takes nothing returns nothing\nendfunction\n"
    "function Yes takes nothing returns boolean\n  return true\nendfunction\n"
    "function MadeForce takes nothing returns force\n"
    "  local force f = CreateForce()\n  call ForceAddPlayer(f, Player(1))\n  return f\nendfunction\n"
    "function MadeTimer takes nothing returns timer\n"
    "  local timer t = CreateTimer()\n  call TimerStart(t, 77.0, false, null)\n  return t\nendfunction\n"
    "function MadeRegion takes nothing returns region\n"
    "  local region r = CreateRegion()\n  call RegionAddRect(r, Rect(0.0, 0.0, 256.0, 256.0))\n  return r\nendfunction\n"
    "function MadeTable takes nothing returns hashtable\n"
    "  local hashtable t = InitHashtable()\n  call SaveInteger(t, 1, 1, 33)\n  return t\nendfunction\n"
    "function MadeBoard takes nothing returns multiboard\n"
    "  local multiboard m = CreateMultiboard()\n  call MultiboardSetRowCount(m, 3)\n"
    "  call MultiboardSetColumnCount(m, 2)\n  return m\nendfunction\n"
    "function Is takes boolean right, string what returns nothing\n"
    "  call BJassAssert(right, what + \" of an entry alone\")\nendfunction\n"
    /* The number is looked up again from a fresh load, as the first one made it. */
    "function Held takes integer n, handle load returns nothing\n"
    "  call BJassAssert(load != null, \"entry \" + I2S(n) + \" keeps its object\")\n"
    "  if id[n] == 0 then\n    set id[n] = GetHandleId(load)\n  endif\n"
    "  call BJassAssert(GetHandleId(load) == id[n], \"entry \" + I2S(n) + \" keeps its number\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set ht = InitHashtable()\n"
    "  call SaveLocationHandle(ht, 1, 1, Location(5.0, 6.0))\n"
    "  call SaveRectHandle(ht, 2, 1, Rect(1.0, 2.0, 3.0, 4.0))\n"
    "  call SaveForceHandle(ht, 3, 1, MadeForce())\n"
    "  call SaveGroupHandle(ht, 4, 1, CreateGroup())\n"
    "  call SaveTimerHandle(ht, 5, 1, MadeTimer())\n"
    "  call SaveTriggerHandle(ht, 6, 1, CreateTrigger())\n"
    "  call SaveUnitHandle(ht, 7, 1, CreateUnit(Player(1), 'hpea', 0.0, 0.0, 0.0))\n"
    "  call SaveItemHandle(ht, 8, 1, CreateItem('ratf', 0.0, 0.0))\n"
    "  call SaveDestructableHandle(ht, 9, 1, CreateDestructable('B0HE', 256.0, 256.0, 0.0, 1.0, 0))\n"
    "  call SaveEffectHandle(ht, 10, 1, AddSpecialEffect(\"none.mdl\", 0.0, 0.0))\n"
    "  call SaveSoundHandle(ht, 11, 1, CreateSound(\"none.wav\", false, false, false, 10, 10, \"\"))\n"
    "  call SetSoundDuration(LoadSoundHandle(ht, 11, 1), 3796)\n"
    "  call SaveRegionHandle(ht, 12, 1, MadeRegion())\n"
    "  call SaveBooleanExprHandle(ht, 13, 1, Condition(function Yes))\n"
    "  call SaveDialogHandle(ht, 14, 1, DialogCreate())\n"
    "  call SaveButtonHandle(ht, 15, 1, DialogAddButton(LoadDialogHandle(ht, 14, 1), \"a\", 0))\n"
    "  call SaveTimerDialogHandle(ht, 16, 1, CreateTimerDialog(LoadTimerHandle(ht, 5, 1)))\n"
    "  call SaveHashtableHandle(ht, 17, 1, MadeTable())\n"
    "  call SaveTextTagHandle(ht, 18, 1, CreateTextTag())\n"
    "  call SaveLightningHandle(ht, 19, 1, AddLightning(\"CLPB\", false, 0.0, 0.0, 9.0, 9.0))\n"
    "  call SaveFogModifierHandle(ht, 20, 1, CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, LoadRectHandle(ht, 2, 1), "
        "false, false))\n"
    "  call SaveQuestHandle(ht, 21, 1, CreateQuest())\n"
    "  call SaveQuestItemHandle(ht, 22, 1, QuestCreateItem(LoadQuestHandle(ht, 21, 1)))\n"
    "  call SaveMultiboardHandle(ht, 23, 1, MadeBoard())\n"
    "  call SaveMultiboardItemHandle(ht, 24, 1, MultiboardGetItem(LoadMultiboardHandle(ht, 23, 1), 0, 0))\n"
    "  call SaveLeaderboardHandle(ht, 25, 1, CreateLeaderboard())\n"
    "  call SaveUnitPoolHandle(ht, 26, 1, CreateUnitPool())\n"
    "  call SaveItemPoolHandle(ht, 27, 1, CreateItemPool())\n"
    "  call SaveTriggerActionHandle(ht, 28, 1, TriggerAddAction(LoadTriggerHandle(ht, 6, 1), function Nop))\n"
    "  call SaveTriggerConditionHandle(ht, 29, 1, TriggerAddCondition(LoadTriggerHandle(ht, 6, 1), Condition(function Yes)))\n"
    "  call SaveTriggerEventHandle(ht, 30, 1, TriggerRegisterTimerEvent(LoadTriggerHandle(ht, 6, 1), 500.0, false))\n"
    "  call SaveImageHandle(ht, 31, 1, CreateImage(\"none.blp\", 64.0, 64.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 2))\n"
    "  call SaveUbersplatHandle(ht, 32, 1, CreateUbersplat(0.0, 0.0, \"HMED\", 255, 255, 255, 255, false, false))\n"
    "  call SaveTrackableHandle(ht, 33, 1, CreateTrackable(\"none.mdl\", 0.0, 0.0, 0.0))\n"
    "  call SaveDefeatConditionHandle(ht, 34, 1, CreateDefeatCondition())\n"
    "  call SavePlayerHandle(ht, 35, 1, Player(3))\n"
    "  call SaveFogStateHandle(ht, 36, 1, FOG_OF_WAR_FOGGED)\n"
    "endfunction\n"
    "function Look takes nothing returns nothing\n"
    "  call Held(1, LoadLocationHandle(ht, 1, 1))\n  call Held(2, LoadRectHandle(ht, 2, 1))\n"
    "  call Held(3, LoadForceHandle(ht, 3, 1))\n  call Held(4, LoadGroupHandle(ht, 4, 1))\n"
    "  call Held(5, LoadTimerHandle(ht, 5, 1))\n  call Held(6, LoadTriggerHandle(ht, 6, 1))\n"
    "  call Held(7, LoadUnitHandle(ht, 7, 1))\n  call Held(8, LoadItemHandle(ht, 8, 1))\n"
    "  call Held(9, LoadDestructableHandle(ht, 9, 1))\n  call Held(10, LoadEffectHandle(ht, 10, 1))\n"
    "  call Held(11, LoadSoundHandle(ht, 11, 1))\n  call Held(12, LoadRegionHandle(ht, 12, 1))\n"
    "  call Held(13, LoadBooleanExprHandle(ht, 13, 1))\n  call Held(14, LoadDialogHandle(ht, 14, 1))\n"
    "  call Held(15, LoadButtonHandle(ht, 15, 1))\n  call Held(16, LoadTimerDialogHandle(ht, 16, 1))\n"
    "  call Held(17, LoadHashtableHandle(ht, 17, 1))\n  call Held(18, LoadTextTagHandle(ht, 18, 1))\n"
    "  call Held(19, LoadLightningHandle(ht, 19, 1))\n  call Held(20, LoadFogModifierHandle(ht, 20, 1))\n"
    "  call Held(21, LoadQuestHandle(ht, 21, 1))\n  call Held(22, LoadQuestItemHandle(ht, 22, 1))\n"
    "  call Held(23, LoadMultiboardHandle(ht, 23, 1))\n  call Held(24, LoadMultiboardItemHandle(ht, 24, 1))\n"
    "  call Held(25, LoadLeaderboardHandle(ht, 25, 1))\n  call Held(26, LoadUnitPoolHandle(ht, 26, 1))\n"
    "  call Held(27, LoadItemPoolHandle(ht, 27, 1))\n  call Held(28, LoadTriggerActionHandle(ht, 28, 1))\n"
    "  call Held(29, LoadTriggerConditionHandle(ht, 29, 1))\n  call Held(30, LoadTriggerEventHandle(ht, 30, 1))\n"
    "  call Held(31, LoadImageHandle(ht, 31, 1))\n  call Held(32, LoadUbersplatHandle(ht, 32, 1))\n"
    "  call Held(33, LoadTrackableHandle(ht, 33, 1))\n  call Held(34, LoadDefeatConditionHandle(ht, 34, 1))\n"
    "  call Held(35, LoadPlayerHandle(ht, 35, 1))\n  call Held(36, LoadFogStateHandle(ht, 36, 1))\n"
    "  call Is(GetLocationX(LoadLocationHandle(ht, 1, 1)) == 5.0 and GetLocationY(LoadLocationHandle(ht, 1, 1)) == 6.0, "
        "\"the location\")\n"
    "  call Is(GetRectMaxX(LoadRectHandle(ht, 2, 1)) == 3.0, \"the rect\")\n"
    "  call Is(IsPlayerInForce(Player(1), LoadForceHandle(ht, 3, 1)) and not IsPlayerInForce(Player(2), "
        "LoadForceHandle(ht, 3, 1)), \"the force\")\n"
    "  call Is(TimerGetTimeout(LoadTimerHandle(ht, 5, 1)) == 77.0, \"the timer\")\n"
    "  call Is(IsTriggerEnabled(LoadTriggerHandle(ht, 6, 1)), \"the trigger\")\n"
    "  call Is(GetUnitTypeId(LoadUnitHandle(ht, 7, 1)) == 'hpea', \"the unit\")\n"
    "  call Is(GetItemTypeId(LoadItemHandle(ht, 8, 1)) == 'ratf', \"the item\")\n"
    "  call Is(GetDestructableTypeId(LoadDestructableHandle(ht, 9, 1)) == 'B0HE', \"the destructable\")\n"
    "  call Is(GetSoundDuration(LoadSoundHandle(ht, 11, 1)) == 3796, \"the sound\")\n"
    "  call Is(IsPointInRegion(LoadRegionHandle(ht, 12, 1), 32.0, 32.0), \"the region\")\n"
    "  call Is(LoadInteger(LoadHashtableHandle(ht, 17, 1), 1, 1) == 33, \"the hashtable\")\n"
    "  call Is(IsQuestEnabled(LoadQuestHandle(ht, 21, 1)), \"the quest\")\n"
    "  call Is(MultiboardGetRowCount(LoadMultiboardHandle(ht, 23, 1)) == 3, \"the multiboard\")\n"
    "  call Is(GetPlayerId(LoadPlayerHandle(ht, 35, 1)) == 3, \"the player\")\n"
    "  call Is(LoadFogStateHandle(ht, 36, 1) == FOG_OF_WAR_FOGGED, \"the fog state\")\n"
    "endfunction\n";

TEST(wc3_hashtable_entries, an_entry_alone_keeps_its_object) {
    cstring_t const path = Test_TempPath("wc3-hashtable-entries.sav");
    he_install_trees();
    T_ASSERT(he_start(he_only_entries));
    he_frames(3);
    T_ASSERT(he_call("Look"));
    T_ASSERT(WriteGame(path));
    T_ASSERT(he_start(he_only_entries)); /* the map starts anew before a load, with other objects in every entry */
    T_ASSERT(ReadGame(path));
    T_ASSERT(he_call("Look"));
    he_frames(3);
    T_ASSERT(he_call("Look"));
    remove(path);
    he_remove_trees();
}

/* A map may change what an entry holds: the variable, the entry and every load name one object. */
TEST(wc3_hashtable_entries, every_load_names_the_same_object) {
    T_ASSERT(he_start(
        "function main takes nothing returns nothing\n"
        "  local hashtable ht = InitHashtable()\n  local location l = Location(3.0, 4.0)\n"
        "  call SaveLocationHandle(ht, 1, 1, l)\n  call SaveLocationHandle(ht, 1, 2, LoadLocationHandle(ht, 1, 1))\n"
        "  set l = null\n"
        "  call BJassAssert(LoadLocationHandle(ht, 1, 1) == LoadLocationHandle(ht, 1, 2), \"two entries, one point\")\n"
        "  call MoveLocation(LoadLocationHandle(ht, 1, 1), 7.0, 8.0)\n"
        "  call BJassAssert(GetLocationX(LoadLocationHandle(ht, 1, 2)) == 7.0, \"moved for both\")\n"
        "  call RemoveSavedHandle(ht, 1, 1)\n"
        "  call BJassAssert(GetLocationY(LoadLocationHandle(ht, 1, 2)) == 8.0, \"the second entry still holds it\")\n"
        "  call RemoveLocation(LoadLocationHandle(ht, 1, 2))\n"
        "  call BJassAssert(LoadLocationHandle(ht, 1, 2) == null and HaveSavedHandle(ht, 1, 2), \"removed, the entry stays\")\n"
        "endfunction\n"));
}

/* hashtable-ended.j and hashtable-ended-when.j: from which look on the entry of an object that ends loads as null. "now"
 * is right after the call, "early" 4 ms later, "step" the next 5 ms step of the clock, "late" at 5.01 s and "" none. The
 * entry itself stays. */
typedef struct {
    cstring_t name, type, made, end, want;
} heEnd_t;

static bool he_end(heEnd_t const *c) {
    static char script[8192];
    int const size = snprintf(script, sizeof(script),
        "globals\n"
        "  hashtable ht = null\n  handle held = null\n  string when = \"\"\n"
        "  trigger t = null\n  unit hero = null\n  dialog menu = null\n  multiboard board = null\n  quest q = null\n"
        "endglobals\n"
        "function Nop takes nothing returns nothing\nendfunction\n"
        "function Yes takes nothing returns boolean\n  return true\nendfunction\n"
        "function Look takes string now returns nothing\n"
        "  if when == \"\" and Load%sHandle(ht, 1, 1) == null then\n    set when = now\n  endif\nendfunction\n"
        "function Early takes nothing returns nothing\n  call Look(\"early\")\nendfunction\n"
        "function Step takes nothing returns nothing\n  call Look(\"step\")\nendfunction\n"
        "function Second takes nothing returns nothing\n  call Look(\"second\")\nendfunction\n"
        "function Late takes nothing returns nothing\n  call Look(\"late\")\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n  set t = CreateTrigger()\n  set menu = DialogCreate()\n  set q = CreateQuest()\n"
        "  set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  set board = CreateMultiboard()\n  call MultiboardSetRowCount(board, 1)\n"
        "  call MultiboardSetColumnCount(board, 1)\n"
        "  call TimerStart(CreateTimer(), 0.004, false, function Early)\n"
        "  call TimerStart(CreateTimer(), 0.005, false, function Step)\n"
        "  call TimerStart(CreateTimer(), 1.0, false, function Second)\n"
        "  call TimerStart(CreateTimer(), 5.01, false, function Late)\n"
        "  call Save%sHandle(ht, 1, 1, %s)\n"
        "  set held = Load%sHandle(ht, 1, 1)\n"
        "  call BJassAssert(held != null, \"%s: there at first\")\n"
        "  %s\n"
        "  call Look(\"now\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(when == \"%s\", \"%s: \" + when)\n"
        "  call BJassAssert(HaveSavedHandle(ht, 1, 1) and held != null, \"%s: the entry and the variable stay\")\n"
        "endfunction\n",
        c->type, c->type, c->made, c->type, c->name, c->end, c->want, c->name, c->name);
    T_ASSERT(size > 0 && (size_t)size < sizeof(script));
    if (!he_start(script)) return false;
    he_frames(51);
    return he_ok(c->name) && he_call("Verify");
}

TEST(wc3_hashtable_entries, the_entry_of_an_ended_object_loads_as_null) {
#define HE_L(Name) "Load" Name "Handle(ht, 1, 1)"
    static heEnd_t const rows[] = {
        { "location", "Location", "Location(1.0, 2.0)", "call RemoveLocation(" HE_L("Location") ")", "now" },
        { "rect", "Rect", "Rect(0.0, 0.0, 9.0, 9.0)", "call RemoveRect(" HE_L("Rect") ")", "now" },
        { "region", "Region", "CreateRegion()", "call RemoveRegion(" HE_L("Region") ")", "now" },
        { "group", "Group", "CreateGroup()", "call DestroyGroup(" HE_L("Group") ")", "now" },
        { "force", "Force", "CreateForce()", "call DestroyForce(" HE_L("Force") ")", "now" },
        { "timer", "Timer", "CreateTimer()", "call DestroyTimer(" HE_L("Timer") ")", "now" },
        { "trigger", "Trigger", "CreateTrigger()", "call DestroyTrigger(" HE_L("Trigger") ")", "now" },
        { "item", "Item", "CreateItem('ratf', 0.0, 0.0)", "call RemoveItem(" HE_L("Item") ")", "now" },
        { "destructable", "Destructable", "CreateDestructable('B0HE', 256.0, 256.0, 0.0, 1.0, 0)",
          "call RemoveDestructable(" HE_L("Destructable") ")", "now" },
        { "removed condition", "TriggerCondition", "TriggerAddCondition(t, Condition(function Yes))",
          "call TriggerRemoveCondition(t, " HE_L("TriggerCondition") ")", "now" },
        { "cleared condition", "TriggerCondition", "TriggerAddCondition(t, Condition(function Yes))",
          "call TriggerClearConditions(t)", "now" },
        { "removed action", "TriggerAction", "TriggerAddAction(t, function Nop)",
          "call TriggerRemoveAction(t, " HE_L("TriggerAction") ")", "now" },
        { "DestroyBoolExpr", "BooleanExpr", "Condition(function Yes)", "call DestroyBoolExpr(" HE_L("BooleanExpr") ")",
          "now" },
        { "dialog", "Dialog", "DialogCreate()", "call DialogDestroy(" HE_L("Dialog") ")", "now" },
        { "button of a destroyed dialog", "Button", "DialogAddButton(menu, \"a\", 0)", "call DialogDestroy(menu)", "now" },
        { "button of a cleared dialog", "Button", "DialogAddButton(menu, \"a\", 0)", "call DialogClear(menu)", "now" },
        { "timer dialog", "TimerDialog", "CreateTimerDialog(CreateTimer())",
          "call DestroyTimerDialog(" HE_L("TimerDialog") ")", "now" },
        { "leaderboard", "Leaderboard", "CreateLeaderboard()", "call DestroyLeaderboard(" HE_L("Leaderboard") ")", "now" },
        { "multiboard", "Multiboard", "CreateMultiboard()", "call DestroyMultiboard(" HE_L("Multiboard") ")", "now" },
        { "released multiboard item", "MultiboardItem", "MultiboardGetItem(board, 0, 0)",
          "call MultiboardReleaseItem(" HE_L("MultiboardItem") ")", "now" },
        { "item of a destroyed quest", "QuestItem", "QuestCreateItem(q)", "call DestroyQuest(q)", "now" },
        { "defeat condition", "DefeatCondition", "CreateDefeatCondition()",
          "call DestroyDefeatCondition(" HE_L("DefeatCondition") ")", "now" },
        { "fog modifier", "FogModifier", "CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, 0.0, 128.0, true, false)",
          "call DestroyFogModifier(" HE_L("FogModifier") ")", "now" },
        { "hashtable", "Hashtable", "InitHashtable()", "call FlushParentHashtable(" HE_L("Hashtable") ")", "now" },
        { "unit pool", "UnitPool", "CreateUnitPool()", "call DestroyUnitPool(" HE_L("UnitPool") ")", "now" },
        { "item pool", "ItemPool", "CreateItemPool()", "call DestroyItemPool(" HE_L("ItemPool") ")", "now" },
        { "unit", "Unit", "CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)", "call RemoveUnit(" HE_L("Unit") ")", "early" },
        { "unit saved as a widget", "Widget", "CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)",
          "call RemoveUnit(LoadUnitHandle(ht, 1, 1))", "early" },
        { "item of a removed hero", "Item", "UnitAddItemById(hero, 'ratf')", "call RemoveUnit(hero)", "early" },
        { "event of a destroyed trigger", "TriggerEvent", "TriggerRegisterTimerEvent(t, 500.0, false)",
          "call DestroyTrigger(t)", "step" },
        { "condition of a destroyed trigger", "TriggerCondition", "TriggerAddCondition(t, Condition(function Yes))",
          "call DestroyTrigger(t)", "step" },
        { "effect", "Effect", "AddSpecialEffect(\"none.mdl\", 0.0, 0.0)", "call DestroyEffect(" HE_L("Effect") ")",
          "late" },
        { "killed hero", "Unit", "hero", "call KillUnit(hero)", "" },
        { "killed tree", "Destructable", "CreateDestructable('B0HE', 256.0, 256.0, 0.0, 1.0, 0)",
          "call KillDestructable(" HE_L("Destructable") ")", "" },
        { "action of a destroyed trigger", "TriggerAction", "TriggerAddAction(t, function Nop)", "call DestroyTrigger(t)",
          "" },
        { "cleared action", "TriggerAction", "TriggerAddAction(t, function Nop)", "call TriggerClearActions(t)", "" },
        { "DestroyCondition", "BooleanExpr", "Condition(function Yes)", "call DestroyCondition(Condition(function Yes))",
          "" },
        { "item of a destroyed multiboard", "MultiboardItem", "MultiboardGetItem(board, 0, 0)",
          "call DestroyMultiboard(board)", "" },
        { "quest", "Quest", "CreateQuest()", "call DestroyQuest(" HE_L("Quest") ")", "" },
        { "sound", "Sound", "CreateSound(\"none.wav\", false, false, false, 10, 10, \"\")",
          "call KillSoundWhenDone(" HE_L("Sound") ")", "" },
        { "text tag", "TextTag", "CreateTextTag()", "call DestroyTextTag(" HE_L("TextTag") ")", "" },
        { "lightning", "Lightning", "AddLightning(\"CLPB\", false, 0.0, 0.0, 9.0, 9.0)",
          "call DestroyLightning(" HE_L("Lightning") ")", "" },
    };
#undef HE_L
    he_install_trees();
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) T_ASSERT(he_end(rows + i));
    he_remove_trees();
}

/* hashtable-ended-when.j: RemoveUnit clears the entry as if it had started a timer of 0.0 for it. So the function that
 * calls it, a trigger it runs, a timer due at the same time and a timer of 0.0 started before still load the unit, one
 * started after it does not. Here from a timer, from a timer of 0.0 between two milliseconds and from a thread that
 * waits 0.0 s after it. */
static char const he_removals[] =
    "globals\n  hashtable ht = null\n  string array when\n  trigger looker = null\n  integer round = 0\nendglobals\n"
    "function Look takes string now returns nothing\n"
    "  if when[round] == null and LoadUnitHandle(ht, round, 1) == null then\n    set when[round] = now\n  endif\n"
    "endfunction\n"
    "function Inside takes nothing returns nothing\n  call Look(\"inside\")\nendfunction\n"
    "function Before takes nothing returns nothing\n  call Look(\"timer before\")\nendfunction\n"
    "function After takes nothing returns nothing\n  call Look(\"timer after\")\nendfunction\n"
    "function Removes takes nothing returns nothing\n"
    "  set round = round + 1\n"
    "  call TimerStart(CreateTimer(), 0.0, false, function Before)\n"
    "  call RemoveUnit(LoadUnitHandle(ht, round, 1))\n"
    "  call Look(\"now\")\n  call TriggerExecute(looker)\n"
    "  call TimerStart(CreateTimer(), 0.0, false, function After)\n"
    "endfunction\n"
    "function Chain takes nothing returns nothing\n"
    "  call TimerStart(CreateTimer(), 0.0, false, function Removes)\nendfunction\n"
    "function Waits takes nothing returns nothing\n"
    "  set round = 3\n  call RemoveUnit(LoadUnitHandle(ht, 3, 1))\n  call Look(\"now\")\n"
    "  call TriggerSleepAction(0.0)\n  call Look(\"after the wait\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n  local integer i = 1\n"
    "  set ht = InitHashtable()\n  set looker = CreateTrigger()\n  call TriggerAddAction(looker, function Inside)\n"
    "  loop\n    exitwhen i > 3\n"
    "    call SaveUnitHandle(ht, i, 1, CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0))\n    set i = i + 1\n  endloop\n"
    "  call TimerStart(CreateTimer(), 0.013, false, function Removes)\n"
    "  call TimerStart(CreateTimer(), 0.013, false, function Inside)\n"
    "  call TimerStart(CreateTimer(), 0.150, false, function Chain)\n"
    "  call TriggerRegisterTimerEvent(t, 0.3, false)\n  call TriggerAddAction(t, function Waits)\n"
    "endfunction\n"
    "function Verify takes nothing returns nothing\n"
    "  call BJassAssert(when[1] == \"timer after\", \"removed by a timer: \" + when[1])\n"
    "  call BJassAssert(when[2] == \"timer after\", \"removed by a timer of 0.0: \" + when[2])\n"
    "  call BJassAssert(when[3] == \"after the wait\", \"removed by a thread: \" + when[3])\n"
    "endfunction\n";

TEST(wc3_hashtable_entries, a_removed_unit_stays_until_a_timer_of_0) {
    T_ASSERT(he_start(he_removals));
    he_frames(8);
    T_ASSERT(he_call("Verify"));
}

/* The last charge ends a potion's number, but its entry keeps giving it, as it does for a used tome. */
TEST(wc3_hashtable_entries, the_entry_of_a_used_up_item_stays) {
    static ItemData_t const potion = { .id = MAKEFOURCC('p','h','e','a'), .perishable = true, .uses = 1 };
    edict_t *item = NULL;
    T_ASSERT(he_start(
        "globals\n  hashtable ht = null\n  item other = null\n  integer id = 0\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  call SaveItemHandle(ht, 1, 1, CreateItem('phea', 0.0, 0.0))\n"
        "  set id = GetHandleId(LoadItemHandle(ht, 1, 1))\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(LoadItemHandle(ht, 1, 1) != null, \"the used potion's entry\")\n"
        "  call BJassAssert(GetHandleId(LoadItemHandle(ht, 1, 1)) == id, \"still names it\")\n"
        "  call RemoveSavedHandle(ht, 1, 1)\n"
        "  set other = CreateItem('ratf', 0.0, 0.0)\n"
        "  call BJassAssert(GetHandleId(other) == id, \"and only the entry held its number\")\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == potion.id) item = ent;
    T_NOT_NULL(item);
    if (!item) return;
    item->data.ItemData = &potion;
    G_GetItem(item)->charges = 1;
    G_ConsumeItemCharge(item);
    he_frames(1);
    T_ASSERT(he_call("Verify"));
}

/* 1.29.2 stores neither null nor an object that is gone and says so, and the entry keeps what it had. */
TEST(wc3_hashtable_entries, a_save_call_refuses_null_and_what_is_gone) {
    T_ASSERT(he_start(
        "globals\n  hashtable ht = null\n  unit living = null\n  unit gone = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  local location l = Location(1.0, 2.0)\n"
        "  set ht = InitHashtable()\n"
        "  set living = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set gone = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call RemoveUnit(gone)\n"
        "  call BJassAssert(SaveUnitHandle(ht, 2, 1, gone), \"a unit is still there right after RemoveUnit\")\n"
        "  call BJassAssert(LoadUnitHandle(ht, 2, 1) == gone, \"and loads\")\n"
        "  call RemoveLocation(l)\n"
        "  call BJassAssert(not SaveLocationHandle(ht, 2, 2, l) and not HaveSavedHandle(ht, 2, 2), \"a removed point\")\n"
        "  call SaveUnitHandle(ht, 2, 3, living)\n"
        "  call BJassAssert(not SaveUnitHandle(ht, 2, 3, null) and LoadUnitHandle(ht, 2, 3) == living, \"null\")\n"
        "  call BJassAssert(not SaveLocationHandle(ht, 2, 3, l) and LoadUnitHandle(ht, 2, 3) == living, \"a removed one\")\n"
        "  call BJassAssert(not SaveAgentHandle(ht, 2, 4, null) and not HaveSavedHandle(ht, 2, 4), \"null as an agent\")\n"
        "  call BJassAssert(SaveAgentHandle(ht, 2, 4, living), \"a unit as an agent\")\n"
        "  call BJassAssert(LoadUnitHandle(ht, 2, 4) == living and LoadWidgetHandle(ht, 2, 4) == living, \"loads as one\")\n"
        "  call BJassAssert(LoadItemHandle(ht, 2, 4) == null and LoadTimerHandle(ht, 2, 4) == null, \"and as no other\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(LoadUnitHandle(ht, 2, 1) == null and HaveSavedHandle(ht, 2, 1), \"gone in the next frame\")\n"
        "  call BJassAssert(gone != null and not SaveUnitHandle(ht, 2, 5, gone), \"the variable is not null, but not stored\")\n"
        "  call BJassAssert(not HaveSavedHandle(ht, 2, 5), \"no entry then\")\n"
        "endfunction\n"));
    he_frames(1);
    T_ASSERT(he_call("Verify"));
}

/* A text of any length comes back whole, where ours kept 255 characters of it, and backslashes stay as they are. */
TEST(wc3_hashtable_entries, a_text_comes_back_whole) {
    cstring_t const path = Test_TempPath("wc3-hashtable-texts.sav");
    T_ASSERT(he_start(
        "globals\n  hashtable ht = null\n  string array text\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  set ht = InitHashtable()\n  set text[0] = \"0123456789abcdef\"\n"
        "  loop\n    exitwhen i == 8\n    call SaveStr(ht, 1, i, text[i])\n    set text[i + 1] = text[i] + text[i]\n"
        "    set i = i + 1\n  endloop\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n    exitwhen i == 8\n"
        "    call BJassAssert(LoadStr(ht, 1, i) == text[i], \"a text of \" + I2S(StringLength(text[i])))\n"
        "    set i = i + 1\n  endloop\n"
        "  call BJassAssert(StringLength(LoadStr(ht, 1, 7)) == 2048, \"2048 characters\")\n"
        "endfunction\n"));
    T_ASSERT(he_call("Verify"));
    T_ASSERT(WriteGame(path) && ReadGame(path));
    T_ASSERT(he_call("Verify"));
    remove(path);
}

/* hashtable-entries.j: no limit on the entries of a table, whose 65537th was lost. Each is found in one step. */
TEST(wc3_hashtable_entries, a_table_holds_more_than_65536_entries) {
    T_ASSERT(he_start(
        "globals\n  hashtable ht = null\n  integer filled = 0\nendglobals\n"
        "function Fill takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n    exitwhen i == 10000\n    call SaveInteger(ht, filled / 7, filled, filled + 1)\n"
        "    set filled = filled + 1\n    set i = i + 1\n  endloop\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n  set ht = InitHashtable()\nendfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(LoadInteger(ht, 0, 0) == 1, \"the first\")\n"
        "  call BJassAssert(LoadInteger(ht, 65536 / 7, 65536) == 65537, \"the 65537th\")\n"
        "  call BJassAssert(LoadInteger(ht, 69999 / 7, 69999) == 70000, \"the last\")\n"
        "  call FlushChildHashtable(ht, 65536 / 7)\n"
        "  call BJassAssert(not HaveSavedInteger(ht, 65536 / 7, 65536), \"flushed\")\n"
        "  call BJassAssert(LoadInteger(ht, 65536 / 7 + 1, 65541) == 65542, \"the next parent key stays\")\n"
        "endfunction\n"));
    FOR_LOOP(i, 7) if (!he_call("Fill")) T_ASSERT(false);
    T_ASSERT(he_call("Verify"));
}

/* A map has 256 hashtables. Flushing one makes room for another at once, which ours refused for the rest of the game,
 * and the old handle never reaches the new table. */
TEST(wc3_hashtable_entries, a_flushed_table_makes_room_for_another) {
    cstring_t const path = Test_TempPath("wc3-hashtable-room.sav");
    T_ASSERT(he_start(
        "globals\n  hashtable array many\n  hashtable flushed = null\n  integer n = 0\nendglobals\n"
        "function Tables takes nothing returns integer\n"
        "  local hashtable t = null\n  set n = 0\n"
        "  loop\n    set t = InitHashtable()\n    exitwhen t == null or n == 400\n    call SaveInteger(t, 1, 1, n)\n"
        "    set many[n] = t\n    set n = n + 1\n  endloop\n"
        "  set t = null\n  return n\nendfunction\n"
        "function Old takes nothing returns nothing\n"
        "  call SaveInteger(flushed, 1, 1, 77)\n  call SaveInteger(flushed, 2, 2, 77)\n"
        "  call BJassAssert(LoadInteger(flushed, 1, 1) == 0, \"the old handle still gives nothing\")\n"
        "  call BJassAssert(LoadInteger(many[0], 1, 1) == 0 and LoadInteger(many[1], 1, 1) == 1, \"nor changes the new ones\")\n"
        "  call BJassAssert(not HaveSavedInteger(many[0], 2, 2) and not HaveSavedInteger(many[1], 2, 2), \"in any key\")\n"
        "  call FlushParentHashtable(flushed)\n"
        "  call BJassAssert(HaveSavedInteger(many[0], 1, 1), \"flushing it again leaves them\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(Tables() == 256, \"tables: \" + I2S(n))\n"
        "  set flushed = many[3]\n"
        "  call FlushParentHashtable(many[3])\n  call FlushParentHashtable(many[4])\n"
        "  call SaveInteger(flushed, 1, 1, 77)\n"
        "  call BJassAssert(flushed != null and LoadInteger(flushed, 1, 1) == 0, \"a flushed one takes nothing\")\n"
        "  call BJassAssert(Tables() == 2, \"room for two: \" + I2S(n))\n"
        "  call Old()\n"
        "endfunction\n"));
    T_ASSERT(WriteGame(path) && ReadGame(path));
    T_ASSERT(he_call("Old"));
    remove(path);
}

/* What one player's machine saves is that machine's alone, as a variable set there is. */
TEST(wc3_hashtable_entries, each_player_has_its_own_value) {
    cstring_t const path = Test_TempPath("wc3-hashtable-lanes.sav");
    T_ASSERT(he_start(
        "globals\n  hashtable ht = null\n  integer array seen\n  unit u = null\n  boolean array has\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call SaveInteger(ht, 1, 1, 5)\n  call SaveInteger(ht, 1, 2, 5 + GetPlayerId(GetLocalPlayer()))\n"
        "  if GetLocalPlayer() == Player(1) then\n"
        "    call SaveInteger(ht, 1, 1, 9)\n    call SaveUnitHandle(ht, 1, 3, u)\n  endif\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n    exitwhen i == 2\n"
        "    if GetLocalPlayer() == Player(i) then\n"
        "      set seen[i] = LoadInteger(ht, 1, 1) * 100 + LoadInteger(ht, 1, 2)\n"
        "      set has[i] = LoadUnitHandle(ht, 1, 3) == u\n    endif\n"
        "    set i = i + 1\n  endloop\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    call BJassAssert(seen[0] == 505 and not has[0], \"player 0 has the shared value: \" + I2S(seen[0]))\n  endif\n"
        "  if GetLocalPlayer() == Player(1) then\n"
        "    call BJassAssert(seen[1] == 906 and has[1], \"player 1 its own: \" + I2S(seen[1]))\n  endif\n"
        "endfunction\n"));
    T_ASSERT(he_call("Verify"));
    T_ASSERT(WriteGame(path) && ReadGame(path));
    T_ASSERT(he_call("Verify"));
    remove(path);
}

/* So does what one machine removes or flushes. */
TEST(wc3_hashtable_entries, each_player_removes_its_own_value) {
    cstring_t const path = Test_TempPath("wc3-hashtable-lane-removals.sav");
    T_ASSERT(he_start(
        "globals\n  hashtable ht = null\n  boolean has = false\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  call SaveInteger(ht, 1, 1, 5)\n  call SaveInteger(ht, 1, 2, 6)\n  call SaveInteger(ht, 2, 1, 7)\n"
        "  if GetLocalPlayer() == Player(1) then\n"
        "    call RemoveSavedInteger(ht, 1, 1)\n    call FlushChildHashtable(ht, 2)\n    call SaveInteger(ht, 3, 1, 8)\n"
        "  endif\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  set has = HaveSavedInteger(ht, 1, 1)\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    call BJassAssert(has and HaveSavedInteger(ht, 1, 1) and LoadInteger(ht, 1, 1) == 5, \"player 0 has the first\")\n"
        "    call BJassAssert(HaveSavedInteger(ht, 2, 1) and LoadInteger(ht, 2, 1) == 7, \"and the flushed one\")\n"
        "    call BJassAssert(not HaveSavedInteger(ht, 3, 1) and LoadInteger(ht, 3, 1) == 0, \"and not player 1's\")\n"
        "  endif\n"
        "  if GetLocalPlayer() == Player(1) then\n"
        "    call BJassAssert(not has and not HaveSavedInteger(ht, 1, 1) and LoadInteger(ht, 1, 1) == 0, \"player 1 has not\")\n"
        "    call BJassAssert(not HaveSavedInteger(ht, 2, 1) and LoadInteger(ht, 2, 1) == 0, \"nor the flushed one\")\n"
        "    call BJassAssert(LoadInteger(ht, 1, 2) == 6 and LoadInteger(ht, 3, 1) == 8, \"but the others\")\n"
        "  endif\n"
        "endfunction\n"));
    T_ASSERT(he_call("Verify"));
    T_ASSERT(WriteGame(path) && ReadGame(path));
    T_ASSERT(he_call("Verify"));
    remove(path);
}

/* GetTriggerWidget and GetOrderTarget answer a unit or a tree, which an entry gives back as one. */
TEST(wc3_hashtable_entries, a_widget_event_answers_what_it_is) {
    he_install_trees();
    T_ASSERT(he_start(
        "globals\n  hashtable ht = null\n  unit u = null\n  unit target = null\n  destructable tree = null\nendglobals\n"
        "function Dies takes nothing returns nothing\n  call SaveWidgetHandle(ht, 1, 1, GetTriggerWidget())\nendfunction\n"
        "function Broke takes nothing returns nothing\n  call SaveWidgetHandle(ht, 1, 2, GetTriggerWidget())\nendfunction\n"
        "function Ordered takes nothing returns nothing\n  call SaveWidgetHandle(ht, 1, 3, GetOrderTarget())\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set ht = InitHashtable()\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set target = CreateUnit(Player(0), 'hfoo', 300.0, 0.0, 0.0)\n"
        "  set tree = CreateDestructable('B0HE', 256.0, 256.0, 0.0, 1.0, 0)\n"
        "  call TriggerRegisterDeathEvent(t, target)\n  call TriggerAddAction(t, function Dies)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterDeathEvent(t, tree)\n  call TriggerAddAction(t, function Broke)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Ordered)\n"
        "  call IssueTargetOrder(u, \"move\", target)\n"
        "  call KillUnit(target)\n  call KillDestructable(tree)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(LoadUnitHandle(ht, 1, 1) == target, \"the dead unit\")\n"
        "  call BJassAssert(LoadDestructableHandle(ht, 1, 2) == tree and LoadUnitHandle(ht, 1, 2) == null, \"the dead tree\")\n"
        "  call BJassAssert(LoadUnitHandle(ht, 1, 3) == target and LoadItemHandle(ht, 1, 3) == null, \"the order's target\")\n"
        "endfunction\n"));
    he_frames(2);
    T_ASSERT(he_call("Verify"));
    he_remove_trees();
}
#endif
