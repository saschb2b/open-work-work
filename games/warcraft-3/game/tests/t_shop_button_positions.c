#ifdef BZ_TESTS
/* A shop's card as 1.29.2 lays it out (tools/parity/probes/shop-button-positions.j on (4)LostTemple.w3m, measured
 * 2026-12-14). Each sold unit and item takes its own Buttonpos. Sold units go in two passes: every unit whose cell no
 * earlier unit took keeps it, then the clashing ones take cells by the card's rule (CommandCard_Place). Sold items go
 * in one pass in list order, and an item with no Buttonpos counts as 0,0. SetAllUnitTypeSlots and
 * SetAllItemTypeSlots (11 after InitBlizzard) do not shorten the authored lists: a Tavern selling 12 Heroes showed
 * all 12, and still did after the slots went down to 4. The engine filled the cells in list order and stopped at the
 * slots, so Poke War's Tavern lost its twelfth Pokemon and showed the rest out of place. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../units/stock.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

#define SBP_INIT_SLOTS 11 // stock slots; Blizzard.j's InitBlizzard sets both kinds to 11
#define SBP_LOW_SLOTS 4   // stock slots; the probe's SetAllUnitTypeSlots(4) and SetAllItemTypeSlots(4)

/* The probe's Heroes and the Tavern's Alchemist, with retail's Buttonpos. */
static const char sbp_balance_slk[] =
    "ID;PWXL;N;E\nB;X1;Y14;D0\nC;X1;Y1;K\"unitBalanceID\"\n"
    "C;Y2;K\"Hpal\"\nC;Y3;K\"Hamg\"\nC;Y4;K\"Hmkg\"\nC;Y5;K\"Hblm\"\nC;Y6;K\"Obla\"\nC;Y7;K\"Ofar\"\nC;Y8;K\"Otch\"\n"
    "C;Y9;K\"Oshd\"\nC;Y10;K\"Udea\"\nC;Y11;K\"Ulic\"\nC;Y12;K\"Udre\"\nC;Y13;K\"Ucrl\"\nC;Y14;K\"Nalc\"\nE\n";
static const char sbp_ui_slk[] =
    "ID;PWXL;N;E\nB;X2;Y14;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"u.mdx\"\nC;X1;Y3;K\"Hamg\"\nC;X2;K\"u.mdx\"\nC;X1;Y4;K\"Hmkg\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y5;K\"Hblm\"\nC;X2;K\"u.mdx\"\nC;X1;Y6;K\"Obla\"\nC;X2;K\"u.mdx\"\nC;X1;Y7;K\"Ofar\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y8;K\"Otch\"\nC;X2;K\"u.mdx\"\nC;X1;Y9;K\"Oshd\"\nC;X2;K\"u.mdx\"\nC;X1;Y10;K\"Udea\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y11;K\"Ulic\"\nC;X2;K\"u.mdx\"\nC;X1;Y12;K\"Udre\"\nC;X2;K\"u.mdx\"\nC;X1;Y13;K\"Ucrl\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y14;K\"Nalc\"\nC;X2;K\"u.mdx\"\nE\n";
static const char sbp_profile_slk[] =
    "ID;PWXL;N;E\nB;X3;Y14;D0\nC;X1;Y1;K\"id\"\nC;X2;K\"Art\"\nC;X3;K\"Buttonpos\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,2\"\nC;X1;Y3;K\"Hamg\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,2\"\n"
    "C;X1;Y4;K\"Hmkg\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,2\"\nC;X1;Y5;K\"Hblm\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,1\"\n"
    "C;X1;Y6;K\"Obla\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,2\"\nC;X1;Y7;K\"Ofar\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,2\"\n"
    "C;X1;Y8;K\"Otch\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,2\"\nC;X1;Y9;K\"Oshd\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,1\"\n"
    "C;X1;Y10;K\"Udea\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,2\"\nC;X1;Y11;K\"Ulic\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,2\"\n"
    "C;X1;Y12;K\"Udre\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,2\"\nC;X1;Y13;K\"Ucrl\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,1\"\n"
    "C;X1;Y14;K\"Nalc\"\nC;X2;K\"a.blp\"\nC;X3;K\"3,2\"\nE\n";
/* The Goblin Merchant's items and a Healing Potion; ItemFunc.txt gives pinv, spro and bspd no Buttonpos. */
static const char sbp_item_slk[] =
    "ID;PWXL;N;E\nB;X2;Y13;D0\nC;X1;Y1;K\"itemID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"pinv\"\nC;X2;K\"i.mdx\"\nC;X1;Y3;K\"spro\"\nC;X2;K\"i.mdx\"\nC;X1;Y4;K\"shea\"\nC;X2;K\"i.mdx\"\n"
    "C;X1;Y5;K\"pnvl\"\nC;X2;K\"i.mdx\"\nC;X1;Y6;K\"stel\"\nC;X2;K\"i.mdx\"\nC;X1;Y7;K\"cnob\"\nC;X2;K\"i.mdx\"\n"
    "C;X1;Y8;K\"prvt\"\nC;X2;K\"i.mdx\"\nC;X1;Y9;K\"tret\"\nC;X2;K\"i.mdx\"\nC;X1;Y10;K\"dust\"\nC;X2;K\"i.mdx\"\n"
    "C;X1;Y11;K\"bspd\"\nC;X2;K\"i.mdx\"\nC;X1;Y12;K\"stwp\"\nC;X2;K\"i.mdx\"\nC;X1;Y13;K\"phea\"\nC;X2;K\"i.mdx\"\nE\n";
static const char sbp_item_config[] =
    "[pinv]\nArt=a.blp\n[spro]\nArt=a.blp\n[shea]\nArt=a.blp\nButtonpos=1,2\n[pnvl]\nArt=a.blp\nButtonpos=2,2\n"
    "[stel]\nArt=a.blp\nButtonpos=3,1\n[cnob]\nArt=a.blp\nButtonpos=0,0\n[prvt]\nArt=a.blp\nButtonpos=1,0\n"
    "[tret]\nArt=a.blp\nButtonpos=0,2\n[dust]\nArt=a.blp\nButtonpos=3,0\n[bspd]\nArt=a.blp\n"
    "[stwp]\nArt=a.blp\nButtonpos=2,1\n[phea]\nArt=a.blp\nButtonpos=0,1\n";

/* The swapped-in tables, what they replaced, and the player looking at the shop. */
typedef struct {
    slkTestData_t *rows[4], *old[4];
    gameClient_t *client;
} sbpFix_t;

static sbpFix_t sbp_install(void) {
    sbpFix_t f = { { parse_slk_string(sbp_balance_slk), parse_slk_string(sbp_ui_slk), parse_slk_string(sbp_profile_slk), parse_slk_string(sbp_item_slk) } };
    reset_entities();
    setup_test_world();
    f.old[0] = G_SetSLKRows("UnitBalance", f.rows[0]);
    f.old[1] = G_SetSLKRows("UnitUI", f.rows[1]);
    f.old[2] = G_SetProfileRows(f.rows[2]);
    f.old[3] = G_SetSLKRows("ItemData", f.rows[3]);
    T_ASSERT(G_TestPushAbilityConfig(sbp_item_config));
    f.client = g_edicts[0].client = &game.clients[0];
    f.client->ps.number = 0;
    return f;
}

static void sbp_restore(sbpFix_t f) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("ItemData", f.old[3]);
    G_SetProfileRows(f.old[2]);
    G_SetSLKRows("UnitUI", f.old[1]);
    G_SetSLKRows("UnitBalance", f.old[0]);
    FOR_LOOP(i, 4) free_slk_rows(f.rows[i]);
}

/* A neutral shop selling these, with InitBlizzard's stock slots. */
static edict_t *sbp_shop(UnitProfile_t *profile) {
    static UnitAbilities_t const abilities = { .abilList = "Aneu", .heroAbilList = "" };
    edict_t *shop = alloc_test_unit(MAKEFOURCC('n','t','a','v'), 0, 0);
    shop->data.UnitProfile = profile;
    shop->data.UnitAbilities = &abilities;
    shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    shop->spawn_time = G_Time();
    G_SetStockSlots(shop, false, SBP_INIT_SLOTS);
    G_SetStockSlots(shop, true, SBP_INIT_SLOTS);
    gi.LinkEntity(shop);
    return shop;
}

/* Each code's card cell (row by row from 0,0) on the shop's card, as the selected shop's command card builds it. */
static void sbp_assert_card(sbpFix_t const *f, edict_t *shop, cstring_t const *codes, uint8_t const *cells, uint8_t count) {
    gameCommandButton_t buttons[12];
    uint8_t const shown = G_GetShopButtons(&(shopItemButtonsParams_t){ .client = f->client, .shop = shop, .buttons = buttons, .max_buttons = 12 });
    T_EQ(shown, count);
    FOR_LOOP(i, count) {
        int32_t cell = -1;
        FOR_LOOP(j, shown) if (!strcmp(buttons[j].command, codes[i])) cell = buttons[j].y * 4 + buttons[j].x;
        T_EQ(cell, cells[i]);
    }
}

TEST(wc3_shop_button_positions, twelve_heroes_keep_their_cells_and_the_clashing_ones_fill_from_the_card_rule) {
    static UnitProfile_t profile = { .sellUnits = "Hpal,Hamg,Hmkg,Hblm,Obla,Ofar,Otch,Oshd,Udea,Ulic,Udre,Ucrl" };
    static cstring_t const codes[] = { "Hpal", "Hamg", "Hmkg", "Hblm", "Obla", "Ofar", "Otch", "Oshd", "Udea", "Ulic", "Udre", "Ucrl" };
    static uint8_t const cells[] = { 10, 8, 9, 4, 11, 7, 6, 5, 3, 2, 1, 0 }; /* 1.29.2's card */
    sbpFix_t f = sbp_install();
    edict_t *shop = sbp_shop(&profile);
    sbp_assert_card(&f, shop, codes, cells, 12);
    G_SetAllStockSlots(false, SBP_LOW_SLOTS);
    sbp_assert_card(&f, shop, codes, cells, 12);
    sbp_restore(f);
}

TEST(wc3_shop_button_positions, a_unit_on_a_free_cell_keeps_it_from_an_earlier_clashing_one) {
    static UnitProfile_t profile = { .sellUnits = "Hpal,Otch,Nalc" };
    static cstring_t const codes[] = { "Hpal", "Otch", "Nalc" };
    static uint8_t const cells[] = { 10, 9, 11 }; /* Otch did not take 3,2, Nalc's own cell */
    sbpFix_t f = sbp_install();
    sbp_assert_card(&f, sbp_shop(&profile), codes, cells, 3);
    sbp_restore(f);
}

TEST(wc3_shop_button_positions, twelve_items_go_in_list_order_and_no_buttonpos_is_0_0) {
    static UnitProfile_t profile = { .sellItems = "pinv,spro,shea,pnvl,stel,cnob,prvt,tret,dust,bspd,stwp,phea" };
    static cstring_t const codes[] = { "pinv", "spro", "shea", "pnvl", "stel", "cnob", "prvt", "tret", "dust", "bspd", "stwp", "phea" };
    static uint8_t const cells[] = { 0, 1, 9, 10, 7, 2, 3, 8, 4, 5, 6, 11 }; /* 1.29.2's card */
    sbpFix_t f = sbp_install();
    edict_t *shop = sbp_shop(&profile);
    sbp_assert_card(&f, shop, codes, cells, 12);
    G_SetAllStockSlots(true, SBP_LOW_SLOTS);
    sbp_assert_card(&f, shop, codes, cells, 12);
    sbp_restore(f);
}

#endif
