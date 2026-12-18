#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/command_card_refresh.h"
#include "../units/stock.h"

static char const shopcmd_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;Y2;X1;K\"Ane2\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K16\nC;X5;K0\nC;X6;K0\n"
    "C;Y3;X1;K\"Aawa\"\nC;X2;K\"Aawa\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;Y4;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n";

static char const shopcmd_unit_balance[] =
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"fused\"\n"
    "C;X5;K\"stockMax\"\nC;X6;K\"stockRegen\"\nC;X7;K\"stockStart\"\nC;X8;K\"bldtm\"\nC;X9;K\"HP\"\n"
    "C;X10;K\"STR\"\nC;X11;K\"AGI\"\nC;X12;K\"INT\"\n"
    "C;Y2;X1;K\"nftb\"\nC;X2;K245\nC;X3;K30\nC;X4;K3\nC;X5;K2\nC;X6;K60\nC;X7;K0\nC;X8;K5\nC;X9;K450\n"
    "C;Y3;X1;K\"nfsp\"\nC;X2;K195\nC;X3;K10\nC;X4;K2\nC;X5;K1\nC;X6;K110\nC;X7;K120\nC;X8;K5\nC;X9;K240\n"
    "C;Y4;X1;K\"Nalc\"\nC;X2;K425\nC;X3;K135\nC;X4;K5\nC;X5;K1\nC;X6;K60\nC;X7;K0\nC;X8;K55\nC;X9;K650\nC;X10;K25\nC;X11;K10\nC;X12;K18\n"
    "C;Y5;X1;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K5\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K55\nC;X9;K650\nC;X10;K22\nC;X11;K13\nC;X12;K17\n"
    "C;Y6;X1;K\"nmer\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\n"
    "C;Y7;X1;K\"ntav\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\n"
    "C;Y8;X1;K\"ngme\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\nE\n";

static char const shopcmd_unit_ui[] =
    "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;Y2;X1;K\"nftb\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"nfsp\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"Nalc\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"Hpal\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";

static char const shopcmd_profile_slk[] =
    "ID;PWXL;N;E\nB;X5;Y3;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Requires\"\nC;X3;K\"Requirescount\"\nC;X4;K\"Awakentip\"\nC;X5;K\"Hotkey\"\n"
    "C;X1;Y2;K\"Nalc\"\nC;X2;K\"TALT\"\nC;X3;K1\n"
    "C;X1;Y3;K\"Hpal\"\nC;X4;K\"Revive Paladin\"\nC;X5;K\"L\"\nE\n";

static char const shopcmd_items[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\nC;X5;K\"stockRegen\"\n"
    "C;Y2;X1;K\"spro\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K2\nC;X5;K60\nE\n";

static char const shopcmd_config[] =
    "[nftb]\nArt=ReplaceableTextures\\CommandButtons\\BTNForestTroll.blp\nButtonpos=0,0\nTip=Hire Forest Troll Berserker\nHotkey=B\n"
    "[nfsp]\nArt=ReplaceableTextures\\CommandButtons\\BTNForestTrollShadowPriest.blp\nButtonpos=1,0\nTip=Hire Forest Troll Shadow Priest\nHotkey=P\n"
    "[Nalc]\nArt=ReplaceableTextures\\CommandButtons\\BTNHeroAlchemist.blp\nButtonpos=0,0\nTip=Summon Alchemist\nHotkey=X\n"
    "[Hpal]\nArt=ReplaceableTextures\\CommandButtons\\BTNHeroPaladin.blp\nHotkey=L\n"
    "[spro]\nArt=ReplaceableTextures\\CommandButtons\\BTNPotion.blp\nButtonpos=0,0\nTip=Purchase Scroll\nHotkey=S\n"
    "[TALT]\nName=An Altar\nDependencyOr=halt\n"
    "[Errors]\nNogold=Not enough gold.\nNolumber=Not enough lumber.\nNofood=Build more Farms.\nOutofstock=Out of stock.\n";

static char const shopcmd_misc[] =
    "[Misc]\nHeroMaxAwakenCostGold=1400\nHeroMaxAwakenCostLumber=350\n"
    "HeroAwakenManaStart=0\nHeroAwakenManaFactor=0.0\nHeroAwakenLifeFactor=0.5\n"
    "AwakenBaseFactor=.80\nAwakenLevelFactor=.20\nAwakenBaseLumberFactor=.80\nAwakenLumberLevelFactor=.20\n"
    "AwakenMaxFactor=8.0\n";

typedef struct {
    char onclick[64];
    char tooltip[512];
    uint8_t hotkey;
    uint32_t flags;
    color32_t color;
    int tex;
} shopcmdButton_t;

static int32_t shopcmd_layer;
static unsigned shopcmd_commandbar_writes;
static unsigned shopcmd_button_count;
static shopcmdButton_t shopcmd_buttons[12];
static unsigned shopcmd_error_count;
static char shopcmd_last_error[128];

static void shopcmd_reset_capture(void) {
    shopcmd_layer = -1;
    shopcmd_commandbar_writes = 0;
    shopcmd_button_count = 0;
    shopcmd_error_count = 0;
    shopcmd_last_error[0] = '\0';
}

static void shopcmd_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE) {
        int32_t const value = *(int32_t const *)data;
        if (value == LAYER_COMMANDBAR) {
            shopcmd_layer = value;
            shopcmd_commandbar_writes++;
            shopcmd_button_count = 0;
        } else if (value == WC3_LAYER_COMMAND_ERROR) {
            shopcmd_layer = value;
        } else if (value == svc_layout) {
            shopcmd_layer = -1;
        }
        return;
    }
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (shopcmd_layer == WC3_LAYER_COMMAND_ERROR) {
        if (frame->text && *frame->text) {
            shopcmd_error_count++;
            strlcpy(shopcmd_last_error, frame->text, sizeof(shopcmd_last_error));
        }
        shopcmd_layer = -1;
    } else if (shopcmd_layer == LAYER_COMMANDBAR && frame->flags.type == FT_COMMANDBUTTON && shopcmd_button_count < 12) {
        shopcmdButton_t *dst = &shopcmd_buttons[shopcmd_button_count++];
        memset(dst, 0, sizeof(*dst));
        if (frame->onclick) strlcpy(dst->onclick, frame->onclick, sizeof(dst->onclick));
        if (frame->tooltip) strlcpy(dst->tooltip, frame->tooltip, sizeof(dst->tooltip));
        dst->hotkey = frame->hotkey;
        dst->flags = frame->flagsvalue;
        dst->color = frame->color;
        dst->tex = frame->tex.index;
    }
}

static void shopcmd_unicast(edict_t *recipient) { (void)recipient; }

static shopcmdButton_t const *shopcmd_find_captured(cstring_t onclick) {
    FOR_LOOP(i, shopcmd_button_count) {
        if (!strcmp(shopcmd_buttons[i].onclick, onclick)) return &shopcmd_buttons[i];
    }
    return NULL;
}

typedef struct {
    slkTestData_t *abil, *old_abil;
    slkTestData_t *bal, *old_bal;
    slkTestData_t *ui, *old_ui;
    slkTestData_t *prof, *old_prof;
    slkTestData_t *items, *old_items;
    stbIniCache_t old_misc;
    void (*old_write)(pfWriteType_t, void const *);
    void (*old_unicast)(edict_t *);
    bool old_connected;
    edict_t *player;
    gameClient_t *client;
} shopcmdFixture_t;

static void shopcmd_begin(shopcmdFixture_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    level.time = SHOP_OPEN_DELAY + 1000u;
    G_ResetClientViews();
    G_CommandErrorReset();
    f->abil = parse_slk_string(shopcmd_abilities);
    f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->bal = parse_slk_string(shopcmd_unit_balance);
    f->old_bal = G_SetSLKRows("UnitBalance", f->bal);
    f->ui = parse_slk_string(shopcmd_unit_ui);
    f->old_ui = G_SetSLKRows("UnitUI", f->ui);
    f->prof = parse_slk_string(shopcmd_profile_slk);
    f->old_prof = G_SetProfileRows(f->prof);
    f->items = parse_slk_string(shopcmd_items);
    f->old_items = G_SetSLKRows("ItemData", f->items);
    f->old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, shopcmd_misc));
    T_ASSERT(G_TestPushAbilityConfig(shopcmd_config));
    f->player = G_GetPlayerEntityByNumber(0);
    f->client = f->player->client;
    f->old_connected = f->client->connected;
    f->old_write = gi.Write;
    f->old_unicast = gi.unicast;
    f->client->connected = true;
    f->client->jass.handicap_revive = 1.0f;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 20;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    gi.Write = shopcmd_write;
    gi.unicast = shopcmd_unicast;
    shopcmd_reset_capture();
}

static void shopcmd_end(shopcmdFixture_t *f) {
    gi.Write = f->old_write;
    gi.unicast = f->old_unicast;
    f->client->connected = f->old_connected;
    G_CommandErrorReset();
    G_ResetClientViews();
    reset_entities();
    G_TestPopAbilityConfig();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f->old_misc;
    free_slk_rows(G_SetSLKRows("ItemData", f->old_items));
    free_slk_rows(f->old_items);
    free_slk_rows(G_SetProfileRows(f->old_prof));
    free_slk_rows(f->old_prof);
    free_slk_rows(G_SetSLKRows("UnitUI", f->old_ui));
    free_slk_rows(f->old_ui);
    free_slk_rows(G_SetSLKRows("UnitBalance", f->old_bal));
    free_slk_rows(f->old_bal);
    free_slk_rows(G_SetSLKRows("AbilityData", f->old_abil));
    free_slk_rows(f->old_abil);
}

static edict_t *shopcmd_unit(uint32_t id, float x, float y, uint32_t player,
                         UnitProfile_t const *profile, UnitAbilities_t const *abilities) {
    static UnitAbilities_t const empty_abils = { 0 };
    static UnitProfile_t const empty_profile = { 0 };
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->collision = 16.0f;
    u->health.value = u->health.max_value = 600.0f;
    u->data.UnitProfile = profile ? profile : &empty_profile;
    u->data.UnitAbilities = abilities ? abilities : &empty_abils;
    u->spawn_time = G_Time();
    gi.LinkEntity(u);
    return u;
}

static void shopcmd_tick_cards(void) {
    level.time += 151u;
    G_UpdateClientCommandCards();
}

/* Issue #2807: a selected shop without Select Hero/Select Unit (Ane2, DataC1=0) must refresh its
 * command card live when a patron moves into/out of range, dies/revives, or changes ownership. */
TEST(wc3_shop_command_buttons, unit_shop_without_select_user_refreshes_card_on_patron_transitions) {
    static UnitProfile_t const camp_profile = { .sellUnits = "nftb" };
    static UnitAbilities_t const camp_abils = { .abilList = "Ane2" };
    shopcmdFixture_t f;
    edict_t *camp, *hero;

    shopcmd_begin(&f);
    camp = shopcmd_unit(FS_SLKKey("nmer"), 0.0f, 0.0f, PLAYER_NEUTRAL_PASSIVE, &camp_profile, &camp_abils);
    camp->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1u;
    G_SetStockSlots(camp, false, 11);
    hero = shopcmd_unit(FS_SLKKey("Hpal"), 900.0f, 0.0f, 0, NULL, NULL);

    G_SelectEntity(f.client, camp);
    Get_Commands_f(f.player);
    T_EQ(shopcmd_button_count, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");
    T_EQ(shopcmd_buttons[0].hotkey, 0u);
    T_ASSERT(strstr(shopcmd_buttons[0].tooltip, "Nearby Patron") != NULL);

    /* Walk into range without deselecting or reselecting the shop. */
    shopcmd_reset_capture();
    hero->s.origin2.x = hero->s.origin.x = 120.0f;
    gi.LinkEntity(hero);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_NOT_NULL(shopcmd_find_captured("button nftb"));
    T_EQ(shopcmd_buttons[0].hotkey, (uint8_t)'B');
    T_ASSERT(strstr(shopcmd_buttons[0].tooltip, "Nearby Patron") == NULL);

    /* Steady state while patron stays in range must not spam command-card rebuilds. */
    shopcmd_reset_capture();
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 0u);

    /* Walk back out of range -> disables live. */
    shopcmd_reset_capture();
    hero->s.origin2.x = hero->s.origin.x = 900.0f;
    gi.LinkEntity(hero);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");
    T_ASSERT(strstr(shopcmd_buttons[0].tooltip, "Nearby Patron") != NULL);

    /* Return into range, then die -> disables live; revive -> re-enables live. */
    hero->s.origin2.x = hero->s.origin.x = 120.0f;
    gi.LinkEntity(hero);
    shopcmd_tick_cards();
    T_NOT_NULL(shopcmd_find_captured("button nftb"));

    shopcmd_reset_capture();
    unit_die(hero, NULL);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");

    shopcmd_reset_capture();
    T_ASSERT(G_ReviveHeroAs(hero, 120.0f, 0.0f, HERO_RETURN_AWAKEN));
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_NOT_NULL(shopcmd_find_captured("button nftb"));

    /* Ownership change to enemy -> disables live; return to owner -> re-enables live. */
    shopcmd_reset_capture();
    hero->s.player = 1;
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");

    shopcmd_reset_capture();
    hero->s.player = 0;
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_NOT_NULL(shopcmd_find_captured("button nftb"));

    shopcmd_end(&f);
}

/* Issue #2807: custom item shops without Select Hero and multi-selected shop subgroups where a
 * non-main peer gains or loses a patron must also refresh the command card live. */
TEST(wc3_shop_command_buttons, item_shop_without_select_user_and_multi_selected_subgroup_refresh_live) {
    static UnitProfile_t const item_profile = { .sellItems = "spro" };
    static UnitProfile_t const camp_profile = { .sellUnits = "nftb" };
    static UnitAbilities_t const ane2_abils = { .abilList = "Ane2" };
    static UnitAbilities_t const bag_abils = { .abilList = "AInv" };
    shopcmdFixture_t f;
    edict_t *shop, *camp0, *camp1, *hero;

    shopcmd_begin(&f);
    shop = shopcmd_unit(FS_SLKKey("ngme"), -800.0f, 0.0f, PLAYER_NEUTRAL_PASSIVE, &item_profile, &ane2_abils);
    shop->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1u;
    G_SetStockSlots(shop, true, 11);
    hero = shopcmd_unit(FS_SLKKey("Hpal"), 1200.0f, 0.0f, 0, NULL, &bag_abils);
    G_InitInventory(hero);

    G_SelectEntity(f.client, shop);
    Get_Commands_f(f.player);
    T_EQ(shopcmd_button_count, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");

    shopcmd_reset_capture();
    hero->s.origin2.x = hero->s.origin.x = -700.0f;
    gi.LinkEntity(hero);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_NOT_NULL(shopcmd_find_captured("button spro"));

    shopcmd_reset_capture();
    hero->s.origin2.x = hero->s.origin.x = 1200.0f;
    gi.LinkEntity(hero);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");

    /* Multi-selected Mercenary Camps: main camp0 stays isolated while hero enters/leaves peer camp1. */
    camp0 = shopcmd_unit(FS_SLKKey("nmer"), 0.0f, 0.0f, PLAYER_NEUTRAL_PASSIVE, &camp_profile, &ane2_abils);
    camp1 = shopcmd_unit(FS_SLKKey("nmer"), 700.0f, 0.0f, PLAYER_NEUTRAL_PASSIVE, &camp_profile, &ane2_abils);
    camp0->spawn_time = camp1->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1u;
    G_SetStockSlots(camp0, false, 11);
    G_SetStockSlots(camp1, false, 11);
    G_DeselectEntity(f.client, shop);
    G_SelectEntity(f.client, camp0);
    G_SelectEntity(f.client, camp1);
    T_EQ(G_GetMainSelectedUnit(f.client), camp0);
    Get_Commands_f(f.player);
    T_STREQ(shopcmd_buttons[0].onclick, "");

    shopcmd_reset_capture();
    hero->s.origin2.x = hero->s.origin.x = 800.0f;
    gi.LinkEntity(hero);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_NOT_NULL(shopcmd_find_captured("button nftb"));

    shopcmd_reset_capture();
    hero->s.origin2.x = hero->s.origin.x = 1400.0f;
    gi.LinkEntity(hero);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");

    shopcmd_end(&f);
}

/* Issue #2812: sold unit buttons stay enabled and clickable on low gold, low lumber, low food, and
 * finite-stock zero stock (grayed via stock_count && !number with cooldown sweep), while unmet
 * Hero requirements and missing patron stay disabled. */
TEST(wc3_shop_command_buttons, unit_shop_unaffordable_and_zero_stock_stay_clickable_and_report_refusals) {
    static UnitProfile_t const camp_profile = { .sellUnits = "nftb,nfsp" };
    static UnitProfile_t const tavern_profile = { .sellUnits = "Nalc" };
    static UnitAbilities_t const ane2_abils = { .abilList = "Ane2" };
    shopcmdFixture_t f;
    edict_t *camp, *tavern, *hero;
    gameCommandButton_t buttons[4];
    shopItemButtonsParams_t query;
    char tooltip[512];

    shopcmd_begin(&f);
    camp = shopcmd_unit(FS_SLKKey("nmer"), 0.0f, 0.0f, PLAYER_NEUTRAL_PASSIVE, &camp_profile, &ane2_abils);
    camp->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1u;
    G_SetStockSlots(camp, false, 11);
    hero = shopcmd_unit(FS_SLKKey("Hpal"), 900.0f, 0.0f, 0, NULL, NULL);
    G_SelectEntity(f.client, camp);

    /* No patron nearby: disabled with localized Nearby Patron requirement and hidden cost line. */
    query = (shopItemButtonsParams_t){ .client = f.client, .shop = camp, .buttons = buttons, .max_buttons = 4 };
    T_EQ(G_GetShopButtons(&query), 2u);
    T_ASSERT(buttons[0].disabled && buttons[0].unmet);
    T_ASSERT(strstr(buttons[0].ubertip, "Nearby Patron") != NULL);
    UI_FormatCommandTooltip(&buttons[0], tooltip, sizeof(tooltip));
    T_ASSERT(strstr(tooltip, "245") == NULL);

    /* Move Hero in range and test low gold -> enabled, clickable, reports Nogold. */
    hero->s.origin2.x = hero->s.origin.x = 120.0f;
    gi.LinkEntity(hero);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 50;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 20;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 5;
    T_EQ(G_GetShopButtons(&query), 2u);
    T_ASSERT(!buttons[0].disabled);
    T_ASSERT(!buttons[1].disabled); /* finite-stock nfsp at 0 stock stays clickable */
    T_ASSERT(buttons[1].stock_count && buttons[1].number == 0u);
    T_ASSERT(buttons[1].cooldown_end_time > buttons[1].cooldown_start_time);

    shopcmd_reset_capture();
    Get_Commands_f(f.player);
    T_NOT_NULL(shopcmd_find_captured("button nftb"));
    T_NOT_NULL(shopcmd_find_captured("button nfsp"));
    T_EQ(shopcmd_buttons[0].hotkey, (uint8_t)'B');
    T_EQ(shopcmd_buttons[1].hotkey, (uint8_t)'P');

    shopcmd_reset_capture();
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "nftb" });
    T_EQ(shopcmd_error_count, 1u);
    T_STREQ(shopcmd_last_error, G_ResolveCommandErrorText(f.client, "Nogold"));
    T_EQ(G_GetStock(camp)->units[0].current, 2);

    /* Low lumber -> enabled, clickable, reports Nolumber. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_EQ(G_GetShopButtons(&query), 2u);
    T_ASSERT(!buttons[0].disabled);
    shopcmd_reset_capture();
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "nftb" });
    T_EQ(shopcmd_error_count, 1u);
    T_STREQ(shopcmd_last_error, G_ResolveCommandErrorText(f.client, "Nolumber"));

    /* Low food -> enabled, clickable, reports Nofood. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 5;
    T_EQ(G_GetShopButtons(&query), 2u);
    T_ASSERT(!buttons[0].disabled);
    shopcmd_reset_capture();
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "nftb" });
    T_EQ(shopcmd_error_count, 1u);
    T_STREQ(shopcmd_last_error, G_ResolveCommandErrorText(f.client, G_FoodCommandErrorKey(f.client, 3)));

    /* Finite zero stock -> dimmed but clickable, reports Outofstock. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 20;
    shopcmd_reset_capture();
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "nfsp" });
    T_EQ(shopcmd_error_count, 1u);
    T_STREQ(shopcmd_last_error, G_ResolveCommandErrorText(f.client, "Outofstock"));

    /* Negative control: Tavern Hero with unmet Altar requirement stays disabled and inert. */
    tavern = shopcmd_unit(FS_SLKKey("ntav"), 0.0f, 0.0f, PLAYER_NEUTRAL_PASSIVE, &tavern_profile, &ane2_abils);
    tavern->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1u;
    G_SetStockSlots(tavern, false, 11);
    G_DeselectEntity(f.client, camp);
    G_SelectEntity(f.client, tavern);
    shopcmd_reset_capture();
    Get_Commands_f(f.player);
    T_EQ(shopcmd_button_count, 1u);
    T_STREQ(shopcmd_buttons[0].onclick, "");
    T_EQ(shopcmd_buttons[0].hotkey, 0u);

    shopcmd_end(&f);
}

/* Sibling root-sweep (#2807 + #2812): Tavern Awaken (Aawa) keeps unaffordable buttons clickable
 * and refreshes live with localized Nearby Patron when a patron enters or leaves range. */
TEST(wc3_shop_command_buttons, tavern_awaken_stays_clickable_when_unaffordable_and_refreshes_live) {
    static UnitProfile_t const tavern_profile = { .sellUnits = "Nalc" };
    static UnitAbilities_t const tavern_abils = { .abilList = "Ane2,Aawa" };
    shopcmdFixture_t f;
    edict_t *tavern, *patron, *dead_hero;
    char awaken_cmd[32], awaken_onclick[48];

    shopcmd_begin(&f);
    tavern = shopcmd_unit(FS_SLKKey("ntav"), 0.0f, 0.0f, PLAYER_NEUTRAL_PASSIVE, &tavern_profile, &tavern_abils);
    tavern->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1u;
    G_SetStockSlots(tavern, false, 11);
    patron = shopcmd_unit(FS_SLKKey("Hpal"), 900.0f, 0.0f, 0, NULL, NULL);
    dead_hero = shopcmd_unit(FS_SLKKey("Hpal"), 2000.0f, 0.0f, 0, NULL, NULL);
    dead_hero->unit_state->hero.level = 1;
    unit_die(dead_hero, NULL);
    unit_begin_decay(dead_hero);
    dead_hero->wait = (float)FRAMETIME / 1000.0f;
    unit_decay_think(dead_hero);
    snprintf(awaken_cmd, sizeof(awaken_cmd), "awaken:%u", (unsigned)dead_hero->s.number);
    snprintf(awaken_onclick, sizeof(awaken_onclick), "button %s", awaken_cmd);

    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    G_SelectEntity(f.client, tavern);
    Get_Commands_f(f.player);
    T_EQ(shopcmd_button_count, 2u);
    T_NULL(shopcmd_find_captured(awaken_onclick));
    T_ASSERT(strstr(shopcmd_buttons[1].tooltip, "Nearby Patron") != NULL);

    /* Move patron into range with 0 gold -> Awaken enables live and clicking reports Nogold. */
    shopcmd_reset_capture();
    patron->s.origin2.x = patron->s.origin.x = 120.0f;
    gi.LinkEntity(patron);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_NOT_NULL(shopcmd_find_captured(awaken_onclick));

    shopcmd_reset_capture();
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", awaken_cmd });
    T_EQ(shopcmd_error_count, 1u);
    T_STREQ(shopcmd_last_error, G_ResolveCommandErrorText(f.client, "Nogold"));
    T_ASSERT(M_IsDead(dead_hero));

    /* Move patron back out -> Awaken disables live with Nearby Patron. */
    shopcmd_reset_capture();
    patron->s.origin2.x = patron->s.origin.x = 900.0f;
    gi.LinkEntity(patron);
    shopcmd_tick_cards();
    T_EQ(shopcmd_commandbar_writes, 1u);
    T_NULL(shopcmd_find_captured(awaken_onclick));
    T_ASSERT(strstr(shopcmd_buttons[1].tooltip, "Nearby Patron") != NULL);

    shopcmd_end(&f);
}
#endif
