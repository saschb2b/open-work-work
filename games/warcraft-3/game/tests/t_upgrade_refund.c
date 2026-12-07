#ifdef BZ_TESTS

/* 1.29.2's Units\MiscGame.txt: "UpgradeRefundRate=0.75 // for a cancelled structure upgrade". The engine gave back
 * everything the upgrade had charged, so starting Town Hall to Keep to bank 320 gold and 210 lumber was free. */

#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    REF_HALL = MAKEFOURCC('h','t','o','w'),
    REF_KEEP = MAKEFOURCC('h','k','e','e'),
    REF_GOLD = 1000, // gold; the player's stock before the upgrade
    REF_LUMBER = 1000, // lumber; the player's stock before the upgrade
    REF_UP_GOLD = 320, // gold; the Keep's 705 less the Town Hall's 385 (UnitBalance.slk)
    REF_UP_LUMBER = 210, // lumber; the Keep's 415 less the Town Hall's 205
};

/* UnitBalance.slk's Town Hall and Keep: costs, hit points and build time as 1.29.2 authors them. */
static const char ref_balance_slk[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K2000\nC;X5;K140\nC;X6;K1\nE\n";
static const char ref_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";

/* The swapped-in tables of one test and what they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *old_balance, *old_ui;
    stbIniCache_t old_misc;
    gameClient_t *client;
    edict_t *hall;
} refFix_t;

/* A Town Hall of player 0 with the Keep upgrade running, under the given Misc text. */
static refFix_t ref_start(char const *misc) {
    static UnitProfile_t const profile = { .upgrade = "hkee" };
    refFix_t f = { parse_slk_string(ref_balance_slk), parse_slk_string(ref_ui_slk), .client = &game.clients[0] };
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    memset(f.client->tech, 0, sizeof(f.client->tech));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = REF_GOLD;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = REF_LUMBER;
    f.hall = alloc_test_unit(REF_HALL, 0, 0);
    f.hall->data.UnitProfile = &profile;
    f.hall->s.player = f.client->ps.number;
    T_ASSERT(G_StartBuildingUpgrade(f.hall, REF_KEEP));
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], REF_GOLD - REF_UP_GOLD);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], REF_LUMBER - REF_UP_LUMBER);
    return f;
}

static void ref_restore(refFix_t f) {
    reset_entities();
    memset(f.client->tech, 0, sizeof(f.client->tech));
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

/* Stock numbers: 320 gold and 210 lumber charged, 240 and 157 returned (157.5 rounds down), 80 and 53 kept. */
TEST(wc3_upgrade_refund, cancelled_keep_upgrade_returns_three_quarters) {
    refFix_t f = ref_start("[Misc]\nUpgradeRefundRate=0.75\n");

    T_ASSERT(G_CancelBuildingUpgrade(f.hall));
    T_ASSERT(!G_BuildingUpgradeActive(f.hall));
    T_EQ(f.hall->class_id, REF_HALL);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], REF_GOLD - 80);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], REF_LUMBER - 53);
    ref_restore(f);
}

/* A map's war3mapMisc.txt lands in the same [Misc] table; neither rate here is the stock one. */
TEST(wc3_upgrade_refund, misc_rate_is_honored) {
    refFix_t f = ref_start("[Misc]\nUpgradeRefundRate=0.3\n");

    T_ASSERT(G_CancelBuildingUpgrade(f.hall));
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], REF_GOLD - REF_UP_GOLD + 96);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], REF_LUMBER - REF_UP_LUMBER + 63);
    ref_restore(f);

    f = ref_start("[Misc]\nUpgradeRefundRate=1.0\n");
    T_ASSERT(G_CancelBuildingUpgrade(f.hall));
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], REF_GOLD);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], REF_LUMBER);
    ref_restore(f);
}

/* Data without the key (a total conversion's own MiscGame.txt) gets the stock rate, not a free cancel. */
TEST(wc3_upgrade_refund, missing_rate_uses_the_stock_one) {
    refFix_t f = ref_start("[Misc]\n");

    T_ASSERT(G_CancelBuildingUpgrade(f.hall));
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], REF_GOLD - 80);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], REF_LUMBER - 53);
    ref_restore(f);
}

/* The inverse: an upgrade that ends because the Town Hall died returns nothing, through the frame's own path. */
TEST(wc3_upgrade_refund, dying_hall_refunds_nothing) {
    refFix_t f = ref_start("[Misc]\nUpgradeRefundRate=0.75\n");

    f.hall->svflags |= SVF_DEADMONSTER;
    G_RunBuildingUpgradeFrame(f.hall);
    T_ASSERT(!G_BuildingUpgradeActive(f.hall));
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], REF_GOLD - REF_UP_GOLD);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], REF_LUMBER - REF_UP_LUMBER);
    ref_restore(f);
}

#endif
