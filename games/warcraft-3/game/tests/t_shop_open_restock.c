#ifdef BZ_TESTS
/* #1767. 1.29.2's Goblin Merchant, polled every 0.1 s (tools/parity/probes/shop-restock.j), first sold at 2.1 s
 * after it appeared, on Lost Temple and when made at 10 s alike, and sold its Dust of Appearance (stock 1,
 * stockRegen 60, stockStart 0) again 60.1 s after each sale: a restock, or a stockStart (a Mercenary Camp's nfsp,
 * 120 s), is there only after its moment, not at it. Ours sold at once and again exactly at 60 s. */
#include "t_utils.h"

static void sor_buy_setup(edict_t **shop, edict_t **hero) {
    static UnitProfile_t profile = { .sellItems = "dust" };
    static UnitAbilities_t shop_abilities = { .abilList = "Apit", .heroAbilList = "" };
    static UnitAbilities_t hero_abilities = { .abilList = "AInv", .heroAbilList = "" };
    edict_t *buyer = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 100, 0);
    edict_t *sale = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);

    buyer->data.UnitAbilities = &hero_abilities, buyer->s.model = 1, buyer->s.player = 0, buyer->collision = 16.0f;
    buyer->health.value = buyer->health.max_value = 100.0f;
    gi.LinkEntity(buyer);
    sale->data.UnitProfile = &profile, sale->data.UnitAbilities = &shop_abilities;
    sale->s.player = PLAYER_NEUTRAL_PASSIVE, sale->collision = 32.0f, sale->spawn_time = G_Time();
    G_AddStock(sale);
    G_GetStock(sale)->item_slots = 11;
    gi.LinkEntity(sale);
    *shop = sale, *hero = buyer;
}

static bool sor_buy(edict_t *shop, edict_t *hero) {
    bool const sold = G_ShopPurchaseItem(&g_edicts[0], shop, MAKEFOURCC('d','u','s','t'));
    FOR_LOOP(slot, G_InventoryCapacity(hero)) if (G_InventoryItem(hero, slot)) G_RemoveItem(G_InventoryItem(hero, slot));
    return sold;
}

TEST(wc3_shop_open_restock, a_shop_sells_after_two_seconds_and_restocks_after_its_interval) {
    const char items[] =
        "ID;PWXL;N;EBB;Y2;X8\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"goldcost\"\nC;Y1;X4;K\"lumbercost\"\n"
        "C;Y1;X5;K\"stockMax\"\nC;Y1;X6;K\"stockRegen\"\nC;Y1;X7;K\"stockStart\"\nC;Y1;X8;K\"droppable\"\n"
        "C;Y2;X1;K\"dust\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X3;K75\nC;Y2;X4;K0\n"
        "C;Y2;X5;K1\nC;Y2;X6;K60\nC;Y2;X7;K0\nC;Y2;X8;K1\nE\n";
    const char abilities[] =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K6\nC;Y2;X4;K0\nC;Y2;X5;K1\nC;Y2;X6;K1\nC;Y2;X7;K1\nE\n";
    slkTestData_t *item_rows = parse_slk_string(items), *old_items = G_SetSLKRows("ItemData", item_rows);
    slkTestData_t *abil_rows = parse_slk_string(abilities), *old_abil = G_SetSLKRows("AbilityData", abil_rows);
    uint32_t const start = level.time;
    edict_t *shop, *hero;

    setup_test_world();
    g_edicts[0].client->ps.number = 0;
    g_edicts[0].client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    sor_buy_setup(&shop, &hero);
    T_ASSERT(G_InventoryCapacity(hero) > 0);
    T_ASSERT(!sor_buy(shop, hero)); /* just made */
    level.time = start + 2000; // ms; 1.29.2 refused at 2.0 s
    T_ASSERT(!sor_buy(shop, hero));
    level.time = start + 2100; // ms; and sold at 2.1 s
    T_ASSERT(sor_buy(shop, hero));
    level.time = start + 62100; // ms; the restock's own moment, 60 s after the sale
    T_ASSERT(!sor_buy(shop, hero));
    level.time = start + 62200; // ms; 1.29.2 sold again 60.1 s after
    T_ASSERT(sor_buy(shop, hero));
    level.time = start;
    G_SetSLKRows("AbilityData", old_abil); free_slk_rows(abil_rows);
    G_SetSLKRows("ItemData", old_items); free_slk_rows(item_rows);
}
#endif
