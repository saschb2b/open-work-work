#ifdef BZ_TESTS
/*
 * t_hashtable_stale_handle.c — a hashtable entry holding a removed unit, item or destructable never gives what took
 * that object's edict slot.
 *
 * In 1.29.2 the entry stays and loads as null, a removed unit's from the next timer on (hashtable-ended.j and
 * hashtable-ended-when.j in tools/parity/probes/). A variable that held the unit is not null: it has the same
 * GetHandleId, and natives given it do nothing. Our entry kept the raw edict pointer, so once G_Spawn gave the slot to
 * something else LoadUnitHandle returned the newcomer, the bug t_stale_handle.c covers for handles held in variables
 * (Footmen Frenzy 9.0 removed a defeated team's shops every 5 seconds and each call removed whatever had taken their
 * slots). A save wrote the newcomer's id for such an entry, so the load handed it the newcomer for good.
 *
 * Covered: a unit entry at its removal and after a unit of another player took the slot; item, destructable and
 * widget entries; and a save holding a removed unit's entry and a live unit's entry.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define HS_REUSE_MS 2000 // ms; past G_Spawn's 1000 ms wait after freetime, so the freed slot is the next one given out

/* A unit of player 1 kept only in a hashtable entry (and in `copy`, to compare with), removed through the entry. */
static char const hs_script[] =
    "globals\n"
    "  hashtable ht = null\n"
    "  unit copy = null\n"
    "  unit newcomer = null\n"
    "  integer shop_id = 0\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set ht = InitHashtable()\n"
    "  set copy = CreateUnit(Player(1), 'hfoo', 512.0, 0.0, 0.0)\n"
    "  set shop_id = GetHandleId(copy)\n"
    "  call SaveUnitHandle(ht, 1, 0, copy)\n"
    "endfunction\n"
    "function remove_shop takes nothing returns nothing\n"
    "  call RemoveUnit(LoadUnitHandle(ht, 1, 0))\n"
    "endfunction\n"
    "function spawn_newcomer takes nothing returns nothing\n"
    "  set newcomer = CreateUnit(Player(2), 'hfoo', 128.0, 0.0, 0.0)\n"
    "  call SaveUnitHandle(ht, 2, 0, newcomer)\n"
    "endfunction\n"
    "function check_removed takes nothing returns nothing\n"
    "  call BJassAssert(LoadUnitHandle(ht, 1, 0) != null, \"at its removal the entry still names the unit\")\n"
    "  call BJassAssert(LoadUnitHandle(ht, 1, 0) == copy, \"as the variable does\")\n"
    "  call BJassAssert(GetUnitTypeId(copy) == 0, \"a removed unit has no type, also while its slot is free\")\n"
    "  call BJassAssert(GetOwningPlayer(copy) == null, \"nor an owner\")\n"
    "endfunction\n"
    "function check_gone takes nothing returns nothing\n"
    "  call BJassAssert(HaveSavedHandle(ht, 1, 0), \"the removed unit's entry is kept\")\n"
    "  call BJassAssert(LoadUnitHandle(ht, 1, 0) == null, \"and loads as null\")\n"
    "  call BJassAssert(copy != null and copy != newcomer, \"the variable still names the removed unit\")\n"
    "  call BJassAssert(GetHandleId(copy) == shop_id, \"which keeps its handle id\")\n"
    "  call BJassAssert(GetUnitTypeId(copy) == 0, \"has no type\")\n"
    "  call BJassAssert(GetOwningPlayer(copy) == null, \"and no owner\")\n"
    "endfunction\n"
    "function touch takes unit u returns nothing\n"
    "  call SetUnitPosition(u, 900.0, 900.0)\n"
    "  call SetUnitOwner(u, Player(3), true)\n"
    "  call KillUnit(u)\n"
    "  call RemoveUnit(u)\n"
    "endfunction\n"
    "function touch_shop takes nothing returns nothing\n"
    "  call BJassAssert(LoadUnitHandle(ht, 2, 0) == newcomer, \"the newcomer's own entry names it\")\n"
    "  call BJassAssert(GetUnitTypeId(newcomer) == 'hfoo', \"the newcomer is a footman\")\n"
    "  call touch(LoadUnitHandle(ht, 1, 0))\n"
    "  call touch(copy)\n"
    "endfunction\n"
    "function check_after_load takes nothing returns nothing\n"
    "  call check_gone()\n"
    "  call BJassAssert(LoadUnitHandle(ht, 2, 0) == newcomer, \"the newcomer's entry still names it\")\n"
    "  call BJassAssert(GetOwningPlayer(LoadUnitHandle(ht, 2, 0)) == Player(2), \"the newcomer is player 2's\")\n"
    "endfunction\n"
    "function remove_newcomer takes nothing returns nothing\n"
    "  call RemoveUnit(LoadUnitHandle(ht, 2, 0))\n"
    "endfunction\n"
    "function check_newcomer_removed takes nothing returns nothing\n"
    "  call BJassAssert(HaveSavedHandle(ht, 2, 0) and LoadUnitHandle(ht, 2, 0) == null, \"a loaded entry ends too\")\n"
    "endfunction\n";

/* The footman of `player` the script created. */
static edict_t *hs_unit_of(uint32_t player) {
    edict_t *found = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == player)
        found = ent;
    return found;
}

/* Calls a script function the way a trigger action runs it, then retires the removals it queued as the tick's end.
 * A failed assertion is reported and cleared, so the next call answers for itself. */
static bool hs_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    G_RunDeferredFrees();
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_hashtable_stale_handle %s: %s\n", function, jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
    return false;
}

/* The removed unit's entry, before and after a unit of player 2 took its slot: it loads as the removed unit while time
 * stands still and as null then, and removing it again through the entry or through the variable leaves the newcomer,
 * whatever natives the script calls. */
TEST(wc3_hashtable_stale_handle, removed_unit_entry_leaves_the_unit_that_took_its_slot) {
    edict_t *shop, *newcomer;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(hs_script));
    shop = hs_unit_of(1);
    T_NOT_NULL(shop);
    T_ASSERT(hs_call("remove_shop"));
    T_ASSERT(shop && !shop->inuse);
    T_ASSERT(hs_call("check_removed"));
    level.time += HS_REUSE_MS;
    T_ASSERT(hs_call("check_gone"));
    T_ASSERT(hs_call("spawn_newcomer"));
    newcomer = hs_unit_of(2);
    T_ASSERT(newcomer == shop); /* the premise: the newcomer took the removed shop's slot */
    T_ASSERT(hs_call("remove_shop"));
    T_ASSERT(hs_call("check_gone"));
    T_ASSERT(hs_call("touch_shop"));
    T_ASSERT(newcomer && newcomer->inuse);
    if (newcomer && newcomer->inuse) {
        T_ASSERT(!(newcomer->s.renderfx & RF_HIDDEN));
        T_ASSERT(!(newcomer->svflags & SVF_DEADMONSTER));
        T_EQ(newcomer->s.player, 2u);
        T_EQ(newcomer->s.origin2.x, 128.0f);
    }
}

/* Item, destructable and widget entries removed, their slots taken by units: the entries load as null and the natives
 * given that leave the units. */
TEST(wc3_hashtable_stale_handle, removed_item_destructable_and_widget_entries_leave_their_slots_next_units) {
    static char const dest_slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"radius\"\n"
        "C;Y2;X1;K\"B0SH\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\nC;Y2;X5;K16\n"
        "E\n";
    slkTestData_t *rows = parse_slk_string(dest_slk), *old_rows;
    edict_t *item = NULL, *dest = NULL, *wid = NULL, *units[3];
    float life[3];

    reset_entities();
    setup_test_world();
    old_rows = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  hashtable ht = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  call SaveItemHandle(ht, 2, 0, CreateItem('spro', 256.0, 256.0))\n"
        "  call SaveDestructableHandle(ht, 3, 0, CreateDestructable('B0SH', -256.0, 256.0, 0.0, 1.0, 0))\n"
        "  call SaveWidgetHandle(ht, 4, 0, CreateUnit(Player(1), 'hfoo', 512.0, 0.0, 0.0))\n"
        "  call BJassAssert(LoadItemHandle(ht, 2, 0) != null, \"the fixture's item exists\")\n"
        "  call BJassAssert(LoadDestructableHandle(ht, 3, 0) != null, \"the fixture's destructable exists\")\n"
        "endfunction\n"
        "function remove_all takes nothing returns nothing\n"
        "  call RemoveItem(LoadItemHandle(ht, 2, 0))\n"
        "  call RemoveDestructable(LoadDestructableHandle(ht, 3, 0))\n"
        "  call RemoveUnit(LoadUnitHandle(ht, 4, 0))\n"
        "endfunction\n"
        "function touch_all takes nothing returns nothing\n"
        "  call BJassAssert(HaveSavedHandle(ht, 2, 0) and LoadItemHandle(ht, 2, 0) == null, \"a removed item\")\n"
        "  call BJassAssert(HaveSavedHandle(ht, 3, 0) and LoadDestructableHandle(ht, 3, 0) == null, \"a removed tree\")\n"
        "  call BJassAssert(HaveSavedHandle(ht, 4, 0) and LoadWidgetHandle(ht, 4, 0) == null, \"a removed widget\")\n"
        "  call BJassAssert(GetItemTypeId(LoadItemHandle(ht, 2, 0)) == 0, \"no item type\")\n"
        "  call BJassAssert(GetDestructableTypeId(LoadDestructableHandle(ht, 3, 0)) == 0, \"no destructable type\")\n"
        "  call BJassAssert(GetWidgetLife(LoadWidgetHandle(ht, 4, 0)) == 0.0, \"no life\")\n"
        "  call SetItemPosition(LoadItemHandle(ht, 2, 0), 900.0, 900.0)\n"
        "  call KillDestructable(LoadDestructableHandle(ht, 3, 0))\n"
        "  call SetWidgetLife(LoadWidgetHandle(ht, 4, 0), 1.0)\n"
        "  call RemoveItem(LoadItemHandle(ht, 2, 0))\n"
        "  call RemoveDestructable(LoadDestructableHandle(ht, 3, 0))\n"
        "  call RemoveUnit(LoadUnitHandle(ht, 4, 0))\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('s','p','r','o')) item = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('B','0','S','H')) dest = ent;
    wid = hs_unit_of(1);
    T_NOT_NULL(item);
    T_NOT_NULL(dest);
    T_NOT_NULL(wid);
    T_ASSERT(hs_call("remove_all"));
    T_ASSERT(item && !item->inuse && dest && !dest->inuse && wid && !wid->inuse);
    level.time += HS_REUSE_MS;
    FOR_LOOP(i, 3) {
        units[i] = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64.0f * i, 0.0f);
        life[i] = units[i]->health.value;
    }
    FOR_LOOP(i, 3) T_ASSERT(units[i] == item || units[i] == dest || units[i] == wid); /* the premise */
    T_ASSERT(hs_call("touch_all"));
    FOR_LOOP(i, 3) {
        T_ASSERT(units[i]->inuse && !(units[i]->s.renderfx & RF_HIDDEN));
        T_EQ(units[i]->s.origin2.x, 64.0f * i);
        T_EQ(units[i]->health.value, life[i]);
    }
    G_SetSLKRows("DestructableData", old_rows);
    free_slk_rows(rows);
}

/* A save holding the removed unit's entry, whose slot the newcomer took, and the newcomer's own entry: the removed
 * unit's entry loads as null, never as the newcomer, and the newcomer's entry still ends when the newcomer is removed
 * and its slot taken again after the load. */
TEST(wc3_hashtable_stale_handle, removed_unit_entry_survives_a_save_as_a_removed_unit) {
    cstring_t filename = Test_TempPath("wc3-hashtable-stale-handle.sav");
    edict_t *shop, *newcomer, *third;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(hs_script));
    shop = hs_unit_of(1);
    T_ASSERT(hs_call("remove_shop"));
    level.time += HS_REUSE_MS;
    T_ASSERT(hs_call("spawn_newcomer"));
    newcomer = hs_unit_of(2);
    T_ASSERT(shop && newcomer == shop);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    T_ASSERT(hs_call("check_after_load"));
    T_ASSERT(hs_call("remove_shop"));
    T_ASSERT(newcomer && newcomer->inuse && !(newcomer->s.renderfx & RF_HIDDEN));
    T_ASSERT(hs_call("remove_newcomer"));
    T_ASSERT(newcomer && !newcomer->inuse);
    level.time += HS_REUSE_MS;
    third = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -128.0f, 0.0f);
    T_ASSERT(third == newcomer); /* the premise: a third unit took the slot after the load */
    T_ASSERT(hs_call("check_newcomer_removed"));
    T_ASSERT(hs_call("remove_newcomer"));
    T_ASSERT(third && third->inuse && !(third->s.renderfx & RF_HIDDEN));
    remove(filename);
}

#endif
