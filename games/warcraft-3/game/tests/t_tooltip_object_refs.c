#ifdef BZ_TESTS
/*
 * Tooltip references to item and upgrade data (issue #522). 1.29.2's texts name ItemData and UpgradeData columns
 * as well as ability and unit ones: the Sentry Wards' "Contains <wswd,uses> charges.", the Spiked Barricades'
 * "Deals <Rosp,base1> damage per attack." and "... by <Rosp,mod1>." Only ability and unit columns were read, and the
 * renderer dropped the rest from '<' to '>'; it now draws what reaches it, so the game resolves these too.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

TEST(wc3_tooltip_object_refs, item_and_upgrade_columns_resolve) {
    static UnitAbilities_t abilities = { .abilList = "AInv", .heroAbilList = "" };
    static char const items_slk[] =
        "ID;PWXL;N;E\nB;X2;Y2;D0\n"
        "C;X1;Y1;K\"itemID\"\nC;X2;K\"uses\"\n"
        "C;X1;Y2;K\"wswd\"\nC;X2;K3\nE\n";
    static char const upgrades_slk[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"base1\"\nC;X3;K\"mod1\"\n"
        "C;X1;Y2;K\"Rosp\"\nC;X2;K12\nC;X3;K1.5\nE\n";
    slkTestData_t *items = parse_slk_string(items_slk), *upgrades = parse_slk_string(upgrades_slk);
    slkTestData_t *old_items, *old_upgrades;
    gameInventoryItem_t out;
    edict_t *unit, *ward;

    reset_entities(); setup_test_world();
    old_items = G_SetSLKRows("ItemData", items), old_upgrades = G_SetSLKRows("UpgradeData", upgrades);
    T_ASSERT(G_TestPushAbilityConfig("[wswd]\nUbertip=\"Contains <wswd,uses> charges; <Rosp,base1> then <Rosp,mod1>; "
                                     "<wswd,nosuch> and <amount> stay.\"\n"));
    unit = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    unit->data.UnitAbilities = &abilities;
    unit->s.model = 1, unit->s.player = 0, unit->health.value = unit->health.max_value = 100.0f;
    gi.LinkEntity(unit);
    ward = alloc_test_unit(MAKEFOURCC('w','s','w','d'), 64, 0);
    ward->s.model = 1, ward->movetype = MOVETYPE_NONE, ward->targtype = TARG_ITEM;
    G_AddItem(ward);
    G_GetItem(ward)->carrier = NULL, G_GetItem(ward)->inventory_slot = -1, G_GetItem(ward)->in_world = true;
    gi.LinkEntity(ward);
    T_ASSERT(G_AddItemToSlot(unit, ward, 0));
    T_ASSERT(G_BuildInventoryItem(unit, ward, 0, &out));
    /* A reference no table has, and a word in angle brackets, reach the renderer as written, as 1.29.2 draws them. */
    T_STREQ(out.ubertip, "Contains 3 charges; 12 then 1.5; <wswd,nosuch> and <amount> stay.");
    G_TestPopAbilityConfig();
    G_SetSLKRows("ItemData", old_items), G_SetSLKRows("UpgradeData", old_upgrades);
    free_slk_rows(items), free_slk_rows(upgrades);
}
#endif
