#ifdef BZ_TESTS
#include "t_utils.h"

extern char const tc_items[], tc_abilities[]; /* t_tome_charges.c */

static void rt_call(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
    G_RunConsumedItemFrees();
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", name, jass_rterror_message(level.vm));
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

TEST(wc3_tome_charges, retained_array_and_alias_survive_cleanup_and_reload) {
    static UnitAbilities_t inventory = { .abilList = "AInv", .heroAbilList = "" };
    cstring_t file = Test_TempPath("retained-tome.bin");
    slkTestData_t *items = parse_slk_string(tc_items), *old_items = G_SetSLKRows("ItemData", items);
    slkTestData_t *abils = parse_slk_string(tc_abilities), *old_abils = G_SetSLKRows("AbilityData", abils);
    uint32_t slot = 0;
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit hero\n"
        "  item array held\n"
        "  item alias\n"
        "endglobals\n"
        "function Pick takes nothing returns nothing\n"
        "  call BJassAssert(UnitAddItem(hero, held[7]), \"pickup\")\n"
        "endfunction\n"
        "function CheckHeld takes nothing returns nothing\n"
        "  call BJassAssert(GetItemCharges(held[7]) == 1, \"delayed charge\")\n"
        "  call BJassAssert(not UnitHasItem(hero, held[7]) and UnitItemInSlot(hero,0) == null, \"empty\")\n"
        "  call BJassAssert(not UnitAddItem(hero, held[7]), \"cannot consume twice\")\n"
        "  call BJassAssert(not UnitUseItem(hero, held[7]), \"cannot use twice\")\n"
        "  set alias = held[7]\n"
        "  set held[7] = null\n"
        "endfunction\n"
        "function CheckAlias takes nothing returns nothing\n"
        "  call BJassAssert(GetItemCharges(alias) == 1, \"alias charge\")\n"
        "endfunction\n"
        "function ReleaseAlias takes nothing returns nothing\n"
        "  set alias = null\n"
        "endfunction\n"
        "function Replace takes nothing returns nothing\n"
        "  set held[7] = CreateItem('tstr', 64., 0.)\n"
        "  call SetItemCharges(held[7], 4)\n"
        "  call BJassAssert(GetItemCharges(alias) == 0, \"stale alias\")\n"
        "  call BJassAssert(GetItemCharges(held[7]) == 4, \"new occupant\")\n"
        "  set held[7] = null\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set hero = CreateUnit(Player(0), 'Hpal', 0., 0., 0.)\n"
        "  set held[7] = CreateItem('tstr', 64., 0.)\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (ent->class_id == MAKEFOURCC('H','p','a','l')) ent->data.UnitAbilities = &inventory;
        if (ent->class_id == MAKEFOURCC('t','s','t','r')) slot = i;
    }
    T_ASSERT(slot);
    rt_call("Pick");
    level.time += 30000;
    G_RunConsumedItemFrees();
    rt_call("CheckHeld");
    rt_call("CheckAlias");
    T_ASSERT(WriteGame(file));
    rt_call("ReleaseAlias");
    T_ASSERT(!g_edicts[slot].inuse);
    T_ASSERT(ReadGame(file));
    G_RunConsumedItemFrees();
    rt_call("CheckAlias");
    rt_call("ReleaseAlias");
    T_ASSERT(!g_edicts[slot].inuse);
    T_ASSERT(ReadGame(file));
    remove(file);
    G_RunConsumedItemFrees();
    rt_call("CheckAlias");
    G_RemoveItem(g_edicts + slot);
    T_ASSERT(!g_edicts[slot].inuse);
    level.time += 1001;
    rt_call("Replace");
    T_EQ(G_ItemCharges(g_edicts + slot), 4);
    T_ASSERT(!jass_holds_item(level.vm, g_edicts + slot));
    rt_call("ReleaseAlias");
    T_EQ(G_ItemCharges(g_edicts + slot), 4);
    G_SetSLKRows("ItemData", old_items);
    G_SetSLKRows("AbilityData", old_abils);
    free_slk_rows(items);
    free_slk_rows(abils);
}
#endif
