#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"
#include "../units/stock.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const shop_retail_abilities_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X1;Y2;K\"Aall\"\nC;X2;K\"Aall\"\nC;X3;K600\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "C;X1;Y3;K\"Aneu\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "C;X1;Y4;K\"Ane2\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K16\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y5;K\"Apit\"\nC;X2;K\"Apit\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y6;K\"Aro1\"\nC;X2;K\"Aroo\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y7;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "E\n";

static char const shop_retail_items_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"lumbercost\"\n"
    "C;X5;K\"stockMax\"\nC;X6;K\"stockRegen\"\nC;X7;K\"stockStart\"\n"
    "C;X8;K\"uses\"\nC;X9;K\"pawnable\"\nC;X10;K\"sellable\"\nC;X11;K\"droppable\"\nC;X12;K\"usable\"\n"
    "C;X1;Y2;K\"phea\"\nC;X2;K\"Objects\\InventoryItems\\PotionRed\\PotionRed.mdx\"\nC;X3;K150\nC;X4;K0\n"
    "C;X5;K2\nC;X6;K120\nC;X7;K440\nC;X8;K1\nC;X9;K1\nC;X10;K1\nC;X11;K1\nC;X12;K1\n"
    "C;X1;Y3;K\"hslv\"\nC;X2;K\"Objects\\InventoryItems\\PotionGreen\\PotionGreen.mdx\"\nC;X3;K100\nC;X4;K0\n"
    "C;X5;K2\nC;X6;K120\nC;X7;K0\nC;X8;K3\nC;X9;K1\nC;X10;K1\nC;X11;K1\nC;X12;K1\n"
    "E\n";

static edict_t *shop_retail_hero(uint32_t player_num, float x, float y) {
    static UnitAbilities_t const hero_ab = { .abilList = "AInv" };
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), x, y);
    hero->data.UnitAbilities = &hero_ab;
    hero->s.player = player_num;
    hero->collision = 16.0f;
    hero->health.value = hero->health.max_value = 500.0f;
    hero->svflags |= SVF_MONSTER;
    G_InitInventory(hero);
    return hero;
}

TEST(wc3_shop_retail, aall_shares_racial_shop_with_allies_and_uses_owner_tech) {
    slkTestData_t *ab_rows = parse_slk_string(shop_retail_abilities_slk);
    slkTestData_t *it_rows = parse_slk_string(shop_retail_items_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_it = G_SetSLKRows("ItemData", it_rows);
    static UnitAbilities_t const vault_ab = { .abilList = "Aall,Apit" };
    static UnitProfile_t const vault_prof = { .makeItems = "hslv,phea" };
    edict_t *ally_ent = &g_edicts[1];
    edict_t *shop, *ally_hero, *keep;
    player_t *p0, *p1;

    reset_entities(); setup_test_world(); level.time = 1000;
    ally_ent->inuse = true;
    ally_ent->client = &game.clients[1];
    game.clients[1].ps.number = 1;
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    p0 = G_GetPlayerByNumber(0);
    p1 = G_GetPlayerByNumber(1);
    G_SetPlayerAlliance(p0, p1, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(p1, p0, ALLIANCE_PASSIVE, true);

    shop = alloc_test_unit(MAKEFOURCC('h','v','l','t'), 0, 0);
    shop->data.UnitAbilities = &vault_ab;
    shop->data.UnitProfile = &vault_prof;
    shop->s.player = 0; shop->collision = 32.0f; shop->spawn_time = 1000;
    shop->health.value = shop->health.max_value = 500.0f;
    G_SetStockSlots(shop, true, 11);

    ally_hero = shop_retail_hero(1, 100, 0);

    /* Without shared control, an ally can still buy from an Aall racial shop. */
    T_ASSERT(!G_UnitCanControl(&game.clients[1], shop));
    T_ASSERT(G_CanUseItemShop(&game.clients[1], shop));
    level.time += SHOP_OPEN_DELAY + 1; /* a new shop sells after its first 2 s (#1767) */
    T_ASSERT(G_ShopPurchaseItem(ally_ent, shop, MAKEFOURCC('h','s','l','v')));
    T_NOT_NULL(G_InventoryItem(ally_hero, 0));
    T_EQ(game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 400);

    /* phea requires TWN2 (e.g. hkee) and has stockStart=440. Makeitems must
     * skip stockStart, and requirements must follow the shop owner (player 0). */
    T_ASSERT(!G_ShopPurchaseItem(ally_ent, shop, MAKEFOURCC('p','h','e','a')));
    keep = alloc_test_unit(MAKEFOURCC('h','k','e','e'), -200, 0);
    keep->s.player = 0; keep->health.value = keep->health.max_value = 1500.0f;
    T_ASSERT(G_ShopPurchaseItem(ally_ent, shop, MAKEFOURCC('p','h','e','a')));
    T_NOT_NULL(G_InventoryItem(ally_hero, 1));
    T_EQ(game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 250);

    /* Charged item pawn refund scales by remaining charges / authored uses:
     * hslv costs 100g with 3 uses; with 1 charge left at 0.5 rate -> floor(100 * 0.5 * 1/3) = 16g, as 1.29.2 paid
     * (drop-item-pawn.j, #1715). */
    {
        edict_t *salve = G_InventoryItem(ally_hero, 0);
        T_NOT_NULL(salve);
        if (salve) {
            G_ItemState(salve)->charges = 1;
            T_ASSERT(G_ShopPawnItem(&(shopPawnItemParams_t){
                .clent = ally_ent, .shop = shop, .carrier = ally_hero, .item = salve }));
            T_EQ(game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 266);
        }
    }

    /* Non-allied player cannot use the Aall shop. */
    G_SetPlayerAlliance(p0, p1, ALLIANCE_PASSIVE, false);
    T_ASSERT(!G_CanUseItemShop(&game.clients[1], shop));

    G_SetSLKRows("ItemData", old_it); free_slk_rows(it_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}

TEST(wc3_shop_retail, construction_and_uprooted_ancient_disable_shop_and_ane2_hides_arrow) {
    slkTestData_t *ab_rows = parse_slk_string(shop_retail_abilities_slk);
    slkTestData_t *it_rows = parse_slk_string(shop_retail_items_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_it = G_SetSLKRows("ItemData", it_rows);
    static UnitAbilities_t const eden_ab = { .abilList = "Aall,Apit,Aro1" };
    static UnitProfile_t const eden_prof = { .makeItems = "hslv" };
    static UnitAbilities_t const tavern_ab = { .abilList = "Ane2" };
    static UnitProfile_t const tavern_prof = { .sellUnits = "hfoo" };
    edict_t *shop, *tavern, *hero;
    ancientRoot_t *root;
    uint32_t arrows = 0;

    reset_entities(); setup_test_world(); level.time = 1000;
    shop = alloc_test_unit(MAKEFOURCC('e','d','e','n'), 0, 0);
    shop->data.UnitAbilities = &eden_ab; shop->data.UnitProfile = &eden_prof;
    shop->s.flags |= EF_BUILDING; shop->aiflags |= AI_IMMOBILE;
    shop->s.player = 0; shop->collision = 32.0f; shop->health.value = shop->health.max_value = 500.0f;

    /* Under construction: shop is unusable. */
    G_AddConstruction(shop);
    T_ASSERT(!G_CanUseItemShop(&game.clients[0], shop));
    G_FreeConstruction(shop);
    T_ASSERT(G_CanUseItemShop(&game.clients[0], shop));

    /* Uprooted Ancient of Wonders: shop is unusable until rooted again. */
    root = G_AddAncientRoot(shop);
    root->ability = MAKEFOURCC('A','r','o','1');
    root->mode = ANCIENT_UPROOTED;
    T_ASSERT(!G_CanUseItemShop(&game.clients[0], shop));
    root->mode = ANCIENT_ROOTED;
    T_ASSERT(G_CanUseItemShop(&game.clients[0], shop));

    /* Ane2 (DataD1=0, Show Unit Indicator = 0) must not spawn an overhead patron arrow. */
    tavern = alloc_test_unit(MAKEFOURCC('n','t','a','v'), 200, 0);
    tavern->data.UnitAbilities = &tavern_ab; tavern->data.UnitProfile = &tavern_prof;
    tavern->s.player = PLAYER_NEUTRAL_PASSIVE; tavern->collision = 32.0f;
    tavern->health.value = tavern->health.max_value = 500.0f;
    hero = shop_retail_hero(0, 260, 0);
    (void)hero;
    G_SelectEntity(&game.clients[0], tavern);
    G_UpdateShopPatronEffect(&game.clients[0]);
    FILTER_EDICTS(e, e->inuse && e->status_effect_code == WC3_EFFECT_SHOP_PATRON_ARROW) arrows++;
    T_EQ(arrows, 0);

    G_SetSLKRows("ItemData", old_it); free_slk_rows(it_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}
#endif
