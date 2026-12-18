#ifdef BZ_TESTS
/* A shop's card as 1.29.2 lays it out (docs/games/warcraft-3/command-card-layout.md#a-shops-card). Both sold items
 * (Sellitems/Makeitems) and sold units (Sellunits) place buttons in one pass in list order via CommandCard_Place,
 * with omitted Buttonpos treated as 0,0. SetAllUnitTypeSlots and SetAllItemTypeSlots (11 after InitBlizzard) do not
 * shorten authored lists: a Tavern selling 12 Heroes still shows all 12 after slots drop to 4. Also covers war3map.w3t
 * and war3map.w3u single-axis and explicit-0 ubpx/ubpy overrides, plus sibling w3a/w3q/JASS single-axis overrides. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../units/stock.h"
#include "../script/jass_ability_presentation.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

#define SBP_INIT_SLOTS 11 // stock slots; Blizzard.j's InitBlizzard sets both kinds to 11
#define SBP_LOW_SLOTS 4   // stock slots; the probe's SetAllUnitTypeSlots(4) and SetAllItemTypeSlots(4)

/* The probe's Heroes, Tavern Heroes, and neutral creeps (omitted Buttonpos vs stock 1,0 / 2,0). */
static const char sbp_balance_slk[] =
    "ID;PWXL;N;E\nB;X1;Y22;D0\nC;X1;Y1;K\"unitBalanceID\"\n"
    "C;Y2;K\"Hpal\"\nC;Y3;K\"Hamg\"\nC;Y4;K\"Hmkg\"\nC;Y5;K\"Hblm\"\nC;Y6;K\"Obla\"\nC;Y7;K\"Ofar\"\nC;Y8;K\"Otch\"\n"
    "C;Y9;K\"Oshd\"\nC;Y10;K\"Udea\"\nC;Y11;K\"Ulic\"\nC;Y12;K\"Udre\"\nC;Y13;K\"Ucrl\"\nC;Y14;K\"Nalc\"\n"
    "C;Y15;K\"Ntin\"\nC;Y16;K\"Nbst\"\nC;Y17;K\"nrat\"\nC;Y18;K\"nmrl\"\nC;Y19;K\"nrog\"\nC;Y20;K\"nass\"\n"
    "C;Y21;K\"nhar\"\nC;Y22;K\"nkog\"\nE\n";
static const char sbp_ui_slk[] =
    "ID;PWXL;N;E\nB;X2;Y22;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"u.mdx\"\nC;X1;Y3;K\"Hamg\"\nC;X2;K\"u.mdx\"\nC;X1;Y4;K\"Hmkg\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y5;K\"Hblm\"\nC;X2;K\"u.mdx\"\nC;X1;Y6;K\"Obla\"\nC;X2;K\"u.mdx\"\nC;X1;Y7;K\"Ofar\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y8;K\"Otch\"\nC;X2;K\"u.mdx\"\nC;X1;Y9;K\"Oshd\"\nC;X2;K\"u.mdx\"\nC;X1;Y10;K\"Udea\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y11;K\"Ulic\"\nC;X2;K\"u.mdx\"\nC;X1;Y12;K\"Udre\"\nC;X2;K\"u.mdx\"\nC;X1;Y13;K\"Ucrl\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y14;K\"Nalc\"\nC;X2;K\"u.mdx\"\nC;X1;Y15;K\"Ntin\"\nC;X2;K\"u.mdx\"\nC;X1;Y16;K\"Nbst\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y17;K\"nrat\"\nC;X2;K\"u.mdx\"\nC;X1;Y18;K\"nmrl\"\nC;X2;K\"u.mdx\"\nC;X1;Y19;K\"nrog\"\nC;X2;K\"u.mdx\"\n"
    "C;X1;Y20;K\"nass\"\nC;X2;K\"u.mdx\"\nC;X1;Y21;K\"nhar\"\nC;X2;K\"u.mdx\"\nC;X1;Y22;K\"nkog\"\nC;X2;K\"u.mdx\"\nE\n";
static const char sbp_profile_slk[] =
    "ID;PWXL;N;E\nB;X3;Y22;D0\nC;X1;Y1;K\"id\"\nC;X2;K\"Art\"\nC;X3;K\"Buttonpos\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,2\"\nC;X1;Y3;K\"Hamg\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,2\"\n"
    "C;X1;Y4;K\"Hmkg\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,2\"\nC;X1;Y5;K\"Hblm\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,1\"\n"
    "C;X1;Y6;K\"Obla\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,2\"\nC;X1;Y7;K\"Ofar\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,2\"\n"
    "C;X1;Y8;K\"Otch\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,2\"\nC;X1;Y9;K\"Oshd\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,1\"\n"
    "C;X1;Y10;K\"Udea\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,2\"\nC;X1;Y11;K\"Ulic\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,2\"\n"
    "C;X1;Y12;K\"Udre\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,2\"\nC;X1;Y13;K\"Ucrl\"\nC;X2;K\"a.blp\"\nC;X3;K\"0,1\"\n"
    "C;X1;Y14;K\"Nalc\"\nC;X2;K\"a.blp\"\nC;X3;K\"3,2\"\nC;X1;Y15;K\"Ntin\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,2\"\n"
    "C;X1;Y16;K\"Nbst\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,2\"\nC;X1;Y17;K\"nrat\"\nC;X2;K\"a.blp\"\n"
    "C;X1;Y18;K\"nmrl\"\nC;X2;K\"a.blp\"\nC;X1;Y19;K\"nrog\"\nC;X2;K\"a.blp\"\nC;X1;Y20;K\"nass\"\nC;X2;K\"a.blp\"\n"
    "C;X1;Y21;K\"nhar\"\nC;X2;K\"a.blp\"\nC;X3;K\"1,0\"\nC;X1;Y22;K\"nkog\"\nC;X2;K\"a.blp\"\nC;X3;K\"2,0\"\nE\n";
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

TEST(wc3_shop_button_positions, clashing_sold_units_go_in_one_pass_list_order) {
    static UnitProfile_t profile_a = { .sellUnits = "Hpal,Otch,Nalc" };
    static UnitProfile_t profile_b = { .sellUnits = "Otch,Hpal,Nalc" };
    static cstring_t const codes_a[] = { "Hpal", "Otch", "Nalc" };
    static cstring_t const codes_b[] = { "Otch", "Hpal", "Nalc" };
    static uint8_t const cells[] = { 10, 11, 9 }; /* 1.29.2 one-pass: first keeps 2,2, second takes 3,2, Nalc backs to 1,2 */
    sbpFix_t f = sbp_install();
    sbp_assert_card(&f, sbp_shop(&profile_a), codes_a, cells, 3);
    sbp_assert_card(&f, sbp_shop(&profile_b), codes_b, cells, 3);
    sbp_restore(f);
}

TEST(wc3_shop_button_positions, non_hero_shop_keeps_omitted_buttonpos_creeps_ahead_of_later_harpy_scout) {
    /* Issue #2815: creeps omitting Buttonpos sit at 0,0 and fill in list order; nhar (1,0) and nkog (2,0)
     * must not jump ahead into (1,0)/(2,0). When nhar is listed first, it keeps (1,0) and nrat takes (0,0). */
    static UnitProfile_t shrine = { .sellUnits = "nrat,nmrl,nrog,nass,nhar,nkog" };
    static UnitProfile_t nhar_first = { .sellUnits = "nhar,nrat,nmrl" };
    static UnitProfile_t twelve_creeps = {
        .sellUnits = "n000,n001,n002,n003,n004,n005,n006,n007,n008,n009,nhar,nkog"
    };
    static cstring_t const shrine_codes[] = { "nrat", "nmrl", "nrog", "nass", "nhar", "nkog" };
    static uint8_t const shrine_cells[] = { 0, 1, 2, 3, 4, 5 };
    static cstring_t const first_codes[] = { "nhar", "nrat", "nmrl" };
    static uint8_t const first_cells[] = { 1, 0, 2 };
    static cstring_t const twelve_codes[] = {
        "n000", "n001", "n002", "n003", "n004", "n005", "n006", "n007", "n008", "n009", "nhar", "nkog"
    };
    static uint8_t const twelve_cells[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
    unitData_t custom[10];
    FOR_LOOP(i, 10) custom[i] = (unitData_t){ MAKEFOURCC('n','r','a','t'), MAKEFOURCC('n','0','0',(char)('0' + i)), 0, NULL };
    mapInfo_t info = { .num_userCreatedUnits = 10, .userCreatedUnits = custom };
    sbpFix_t f = sbp_install();
    mapInfo_t const *const prev_mapinfo = level.mapinfo;
    level.mapinfo = &info;
    G_SetMapUnitOverrides(&info);
    sbp_assert_card(&f, sbp_shop(&shrine), shrine_codes, shrine_cells, 6);
    sbp_assert_card(&f, sbp_shop(&nhar_first), first_codes, first_cells, 3);
    sbp_assert_card(&f, sbp_shop(&twelve_creeps), twelve_codes, twelve_cells, 12);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = prev_mapinfo;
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

TEST(wc3_shop_button_positions, w3t_item_buttonpos_overrides_apply_single_axis_and_zero_edits) {
    /* Retail 1.29.2 (measured on ngme Sellitems and hvlt Makeitems): war3map.w3t ubpx/ubpy overrides
     * move both custom and modified standard items, preserving the unedited stock coordinate (or 0 when omitted). */
    int32_t v0 = 0, v1 = 1, v2 = 2, v3 = 3;
    unitModification_t m_i000[] = { { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v3 } };
    unitModification_t m_i001[] = { { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v0 } };
    unitModification_t m_i002[] = {
        { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v1 },
        { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v1 },
    };
    unitModification_t m_i003[] = { { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v2 } };
    unitModification_t m_i004[] = {
        { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v0 },
        { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v0 },
    };
    unitModification_t m_dust[] = { { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v1 } };
    unitModification_t m_i005[] = { { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v2 } };
    unitData_t orig_items[] = { { MAKEFOURCC('d','u','s','t'), 0, 1, m_dust } };
    unitData_t custom_items[] = {
        { MAKEFOURCC('s','h','e','a'), MAKEFOURCC('I','0','0','0'), 1, m_i000 },
        { MAKEFOURCC('p','n','v','l'), MAKEFOURCC('I','0','0','1'), 1, m_i001 },
        { MAKEFOURCC('p','i','n','v'), MAKEFOURCC('I','0','0','2'), 2, m_i002 },
        { MAKEFOURCC('s','p','r','o'), MAKEFOURCC('I','0','0','3'), 1, m_i003 },
        { MAKEFOURCC('s','t','e','l'), MAKEFOURCC('I','0','0','4'), 2, m_i004 },
        { MAKEFOURCC('d','u','s','t'), MAKEFOURCC('I','0','0','5'), 1, m_i005 },
    };
    mapInfo_t info = {
        .num_originalItems = 1, .originalItems = orig_items,
        .num_userCreatedItems = 6, .userCreatedItems = custom_items,
    };
    static UnitProfile_t sell_prof = { .sellItems = "I000,I001,I002,I003,I004,shea,dust,I005" };
    static UnitProfile_t make_prof = { .makeItems = "cnob,I004,prvt,I000,I001,I002,I003" };
    static cstring_t const sell_codes[] = { "I000", "I001", "I002", "I003", "I004", "shea", "dust", "I005" };
    /* I005 (from stock dust 3,0, ubpx=2 -> 2,0) inherits stock y=0 (not edited dust's y=1; retail 1.29.2, #2825),
     * colliding with I001 at cell 2 and shifting to the next free cell 3 (3,0), while edited dust takes cell 7 (3,1). */
    static uint8_t const sell_cells[] = { 11, 2, 5, 8, 0, 9, 7, 3 };
    static cstring_t const make_codes[] = { "cnob", "I004", "prvt", "I000", "I001", "I002", "I003" };
    static uint8_t const make_cells[] = { 0, 1, 2, 11, 3, 5, 8 }; /* one-pass: cnob 0, I004 1, prvt 2, I001 3 */
    sbpFix_t f = sbp_install();
    mapInfo_t const *const prev_mapinfo = level.mapinfo;
    level.mapinfo = &info;
    G_SetMapUnitOverrides(&info);
    sbp_assert_card(&f, sbp_shop(&sell_prof), sell_codes, sell_cells, 8);
    edict_t *vault = sbp_shop(&make_prof);
    vault->s.player = 0;
    sbp_assert_card(&f, vault, make_codes, make_cells, 7);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = prev_mapinfo;
    sbp_restore(f);
}

TEST(wc3_shop_button_positions, w3u_unit_buttonpos_single_axis_and_zero_overrides) {
    /* Retail 1.29.2: single-axis ubpx/ubpy overrides preserve the unedited stock coordinate (or 0 when omitted). */
    int32_t v0 = 0, v1 = 1, v2 = 2;
    unitModification_t m_n006[] = { { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v0 } };
    unitModification_t m_n007[] = { { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v0 } };
    unitModification_t m_n008[] = { { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v0 } };
    unitModification_t m_n009[] = {
        { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v0 },
        { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v0 },
    };
    unitModification_t m_n00a[] = { { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v2 } };
    unitModification_t m_n00b[] = { { MAKEFOURCC('u','b','p','y'), mod_int, 0, 0, &v1 } };
    unitData_t custom_units[] = {
        { MAKEFOURCC('N','t','i','n'), MAKEFOURCC('N','0','0','6'), 1, m_n006 },
        { MAKEFOURCC('N','a','l','c'), MAKEFOURCC('N','0','0','7'), 1, m_n007 },
        { MAKEFOURCC('n','h','a','r'), MAKEFOURCC('n','0','0','8'), 1, m_n008 },
        { MAKEFOURCC('N','b','s','t'), MAKEFOURCC('N','0','0','9'), 2, m_n009 },
        { MAKEFOURCC('n','r','a','t'), MAKEFOURCC('n','0','0','A'), 1, m_n00a },
        { MAKEFOURCC('n','m','r','l'), MAKEFOURCC('n','0','0','B'), 1, m_n00b },
    };
    mapInfo_t info = { .num_userCreatedUnits = 6, .userCreatedUnits = custom_units };
    static UnitProfile_t profile = { .sellUnits = "N006,N007,n008,N009,n00A,n00B" };
    static cstring_t const codes[] = { "N006", "N007", "n008", "N009", "n00A", "n00B" };
    static uint8_t const cells[] = { 8, 3, 0, 1, 2, 4 };
    sbpFix_t f = sbp_install();
    mapInfo_t const *const prev_mapinfo = level.mapinfo;
    level.mapinfo = &info;
    G_SetMapUnitOverrides(&info);
    sbp_assert_card(&f, sbp_shop(&profile), codes, cells, 6);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = prev_mapinfo;
    sbp_restore(f);
}

TEST(wc3_shop_button_positions, single_axis_w3a_w3q_and_jass_ability_pos_overrides) {
    /* Retail 1.29.2: single-axis abpx/abpy (w3a), gbpx/gbpy (w3q), and JASS BlzSetAbilityPosX on an ability
     * omitting Buttonpos preserve the other coordinate (defaulting omitted axis to 0, never 255). */
    static const char extra_cfg[] =
        "[R00A]\nArt=a.blp\nButtonpos=1,2\n[A00A]\nArt=a.blp\nButtonpos=1,2\n[A00B]\nArt=a.blp\n";
    int32_t v0 = 0, v2 = 2, v3 = 3;
    unitModification_t m_q0[] = { { MAKEFOURCC('g','b','p','x'), mod_int, 0, 0, &v2 } };
    unitModification_t m_q1[] = { { MAKEFOURCC('g','b','p','y'), mod_int, 0, 0, &v0 } };
    unitModification_t m_a0[] = { { MAKEFOURCC('a','b','p','x'), mod_int, 0, 0, &v3 } };
    unitModification_t m_a1[] = { { MAKEFOURCC('a','b','p','y'), mod_int, 0, 0, &v0 } };
    unitData_t custom_upg[] = {
        { MAKEFOURCC('R','0','0','A'), MAKEFOURCC('R','0','0','0'), 1, m_q0 },
        { MAKEFOURCC('R','0','0','A'), MAKEFOURCC('R','0','0','1'), 1, m_q1 },
    };
    unitData_t custom_ab[] = {
        { MAKEFOURCC('A','0','0','A'), MAKEFOURCC('A','0','0','0'), 1, m_a0 },
        { MAKEFOURCC('A','0','0','A'), MAKEFOURCC('A','0','0','1'), 1, m_a1 },
    };
    mapInfo_t info = {
        .num_userCreatedUpgrades = 2, .userCreatedUpgrades = custom_upg,
        .num_userCreatedAbilities = 2, .userCreatedAbilities = custom_ab,
    };
    static const char upg_slk[] =
        "ID;PWXL;N;E\nB;X2;Y2;D0\nC;X1;Y1;K\"upgradeID\"\nC;X2;K\"maxlevel\"\nC;X1;Y2;K\"R00A\"\nC;X2;K1\nE\n";
    static const char ab_slk[] =
        "ID;PWXL;N;E\nB;X2;Y3;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"code\"\n"
        "C;X1;Y2;K\"A00A\"\nC;X2;K\"AHhb\"\nC;X1;Y3;K\"A00B\"\nC;X2;K\"AHhb\"\nE\n";
    slkTestData_t *upg_rows = parse_slk_string(upg_slk), *ab_rows = parse_slk_string(ab_slk);
    sbpFix_t f = sbp_install();
    slkTestData_t *old_upg = G_SetSLKRows("UpgradeData", upg_rows);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    T_ASSERT(G_TestPushAbilityConfig(extra_cfg));
    G_SetMapUpgradeOverrides(&info);
    G_SetMapAbilityOverrides(&info);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    gameCommandButton_t btn;

    T_ASSERT(G_BuildCommandButton(unit, "R000", true, 1, &btn));
    T_EQ(btn.x, 2); T_EQ(btn.y, 2);
    T_ASSERT(G_BuildCommandButton(unit, "R001", true, 1, &btn));
    T_EQ(btn.x, 1); T_EQ(btn.y, 0);
    T_ASSERT(G_BuildCommandButton(unit, "A000", false, 0, &btn));
    T_EQ(btn.x, 3); T_EQ(btn.y, 2);
    T_ASSERT(G_BuildCommandButton(unit, "A001", false, 0, &btn));
    T_EQ(btn.x, 1); T_EQ(btn.y, 0);

    G_SetAbilityPositionOverride(MAKEFOURCC('A','0','0','B'), ABILITY_POS_X, 2);
    T_ASSERT(G_BuildCommandButton(unit, "A00B", false, 0, &btn));
    T_EQ(btn.x, 2); T_EQ(btn.y, 0);

    G_ClearAbilityPresentationOverrides();
    G_SetMapAbilityOverrides(NULL);
    G_SetMapUpgradeOverrides(NULL);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old_ab);
    G_SetSLKRows("UpgradeData", old_upg);
    free_slk_rows(ab_rows);
    free_slk_rows(upg_rows);
    sbp_restore(f);
}

TEST(wc3_shop_button_positions, select_user_button_shifts_when_merchandise_takes_3_2) {
    /* Retail 1.29.2 (measured on ngme with I000 at 3,2): Select Hero (Anei, 3,2) shifts to 2,2 via
     * CommandCard_Place instead of being dropped when a sold item occupies 3,2. */
    static const char ab_slk[] =
        "ID;PWXL;N;E\nB;X4;Y2;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataC1\"\nC;X4;K\"DataA1\"\n"
        "C;X1;Y2;K\"Aneu\"\nC;X2;K\"Aneu\"\nC;X3;K1\nC;X4;K900\nE\n";
    static const char anei_cfg[] = "[Anei]\nArt=a.blp\nButtonpos=3,2\n";
    int32_t v3 = 3;
    unitModification_t m_i000[] = { { MAKEFOURCC('u','b','p','x'), mod_int, 0, 0, &v3 } };
    unitData_t custom_items[] = { { MAKEFOURCC('s','h','e','a'), MAKEFOURCC('I','0','0','0'), 1, m_i000 } };
    mapInfo_t info = { .num_userCreatedItems = 1, .userCreatedItems = custom_items };
    static UnitProfile_t sell_prof = { .sellItems = "I000" };
    static cstring_t const codes[] = { "I000", SHOP_SELECT_USER_COMMAND };
    static uint8_t const cells[] = { 11, 10 };
    slkTestData_t *ab_rows = parse_slk_string(ab_slk);
    sbpFix_t f = sbp_install();
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    mapInfo_t const *const prev_mapinfo = level.mapinfo;
    T_ASSERT(G_TestPushAbilityConfig(anei_cfg));
    level.mapinfo = &info;
    G_SetMapUnitOverrides(&info);
    sbp_assert_card(&f, sbp_shop(&sell_prof), codes, cells, 2);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = prev_mapinfo;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old_ab);
    free_slk_rows(ab_rows);
    sbp_restore(f);
}

#endif
