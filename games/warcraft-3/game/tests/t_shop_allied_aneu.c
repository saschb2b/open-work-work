#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"
#include "../units/stock.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Battle Tanks gives each team's shops to a computer player (10, 11) allied with the team and marks them with A016,
 * a custom Aneu ("Fahrzeug wählen") whose Interaction Type is 3: Any Unit w/Inventory plus Any Non-Building. */
static char const allied_aneu_abilities_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X1;Y2;K\"A016\"\nC;X2;K\"Aneu\"\nC;X3;K384\nC;X4;K3\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y3;K\"Apit\"\nC;X2;K\"Apit\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y4;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "E\n";

static char const allied_aneu_items_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"lumbercost\"\n"
    "C;X5;K\"stockMax\"\nC;X6;K\"stockRegen\"\nC;X7;K\"stockStart\"\n"
    "C;X8;K\"uses\"\nC;X9;K\"pawnable\"\nC;X10;K\"sellable\"\nC;X11;K\"droppable\"\nC;X12;K\"usable\"\n"
    "C;X1;Y2;K\"hslv\"\nC;X2;K\"Objects\\InventoryItems\\PotionGreen\\PotionGreen.mdx\"\nC;X3;K100\nC;X4;K0\n"
    "C;X5;K2\nC;X6;K120\nC;X7;K0\nC;X8;K3\nC;X9;K1\nC;X10;K1\nC;X11;K1\nC;X12;K1\n"
    "E\n";

static edict_t *allied_aneu_shop(UnitProfile_t const *profile, float x) {
    static UnitAbilities_t const shop_ab = { .abilList = "Apit,A016" };
    edict_t *shop = alloc_test_unit(MAKEFOURCC('h','0','0','3'), x, 0);
    shop->data.UnitAbilities = &shop_ab;
    shop->data.UnitProfile = profile;
    shop->s.player = 10; shop->collision = 32.0f; shop->spawn_time = 1000;
    shop->s.flags |= EF_BUILDING; shop->aiflags |= AI_IMMOBILE;
    shop->health.value = shop->health.max_value = 50000.0f;
    return shop;
}

TEST(wc3_shop_allied_aneu, allied_computer_shops_serve_the_team_and_not_its_enemies) {
    slkTestData_t *ab_rows = parse_slk_string(allied_aneu_abilities_slk);
    slkTestData_t *it_rows = parse_slk_string(allied_aneu_items_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_it = G_SetSLKRows("ItemData", it_rows);
    static UnitAbilities_t const hero_ab = { .abilList = "AInv" };
    static UnitProfile_t const arsenal_prof = { .sellItems = "hslv" };
    static UnitProfile_t const factory_prof = { .sellUnits = "Hamg" };
    edict_t *ally_ent = &g_edicts[1];
    edict_t *arsenal, *factory, *hero;
    player_t *p1, *p10;

    reset_entities(); setup_test_world(); level.time = 1000;
    ally_ent->inuse = true;
    ally_ent->client = &game.clients[1];
    game.clients[1].ps.number = 1;
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    p1 = G_GetPlayerByNumber(1);
    p10 = G_GetPlayerByNumber(10);
    G_SetPlayerAlliance(p10, p1, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(p1, p10, ALLIANCE_PASSIVE, true);

    arsenal = allied_aneu_shop(&arsenal_prof, 0);
    factory = allied_aneu_shop(&factory_prof, 600);
    G_SetStockSlots(arsenal, true, 11);
    hero = alloc_test_unit(MAKEFOURCC('H','0','0','9'), 300, 0);
    hero->data.UnitAbilities = &hero_ab;
    hero->s.player = 1; hero->collision = 16.0f; hero->svflags |= SVF_MONSTER;
    hero->health.value = hero->health.max_value = 500.0f;
    G_InitInventory(hero);

    /* The team's players control nothing of player 10's; the Aneu on its shops is what lets them buy there. */
    T_ASSERT(!G_UnitCanControl(&game.clients[1], arsenal));
    T_ASSERT(G_CanUseItemShop(&game.clients[1], arsenal));
    T_ASSERT(G_CanUseUnitShop(&game.clients[1], factory));
    level.time += SHOP_OPEN_DELAY + 1; /* a new shop sells after its first 2 s (#1767) */
    T_ASSERT(G_ShopPurchaseItem(ally_ent, arsenal, MAKEFOURCC('h','s','l','v')));
    T_NOT_NULL(G_InventoryItem(hero, 0));
    T_EQ(game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 400);

    /* Interaction Type 3 is two flags, not an unknown value: the Hero, a non-building, is the tank factory's buyer. */
    T_ASSERT(G_FindUnitShopPatron(&game.clients[1], factory) == hero);

    /* An enemy of the shop's owner is not served, though its Hero stands in range. */
    G_SetPlayerAlliance(p10, p1, ALLIANCE_PASSIVE, false);
    T_ASSERT(!G_CanUseItemShop(&game.clients[1], arsenal));
    T_ASSERT(!G_CanUseUnitShop(&game.clients[1], factory));
    T_NULL(G_FindUnitShopPatron(&game.clients[1], factory));

    G_SetPlayerAlliance(p1, p10, ALLIANCE_PASSIVE, false);
    G_SetSLKRows("ItemData", old_it); free_slk_rows(it_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}

#endif
