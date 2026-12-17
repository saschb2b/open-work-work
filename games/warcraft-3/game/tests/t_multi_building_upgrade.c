#ifdef BZ_TESTS
/* Multi-selected building upgrades, subgroup cancel, and mixed-state command cards (issue #2757).
 * Measured against retail Warcraft III 1.29.2: clicking an upgrade upgrades every eligible building in the focused
 * subgroup in selection order as resources and TechMaxAllowed allow, stays silent on partial affordability, reports
 * one error when zero buildings can upgrade, keeps upgrade buttons usable while idle peers remain alongside upgrading
 * or training ones, and cancels upgrading peers together via Cancel. */
#include "t_utils.h"

#define MBU_TOWER  MAKEFOURCC('h','w','t','w')
#define MBU_CUSTOM MAKEFOURCC('h','0','0','0')
#define MBU_ARCANE MAKEFOURCC('h','a','t','w')
#define MBU_HALL   MAKEFOURCC('h','t','o','w')
#define MBU_KEEP   MAKEFOURCC('h','k','e','e')
#define MBU_PEAS   MAKEFOURCC('h','p','e','a')

static char const mbu_balance_slk[] =
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"fmade\"\n"
    "C;X5;K\"fused\"\nC;X6;K\"bldtm\"\nC;X7;K\"HP\"\nC;X8;K\"isbldg\"\n"
    "C;Y2;X1;K\"hwtw\"\nC;X2;K30\nC;X3;K20\nC;X4;K0\nC;X5;K0\nC;X6;K25\nC;X7;K300\nC;X8;K1\n"
    "C;Y3;X1;K\"h000\"\nC;X2;K30\nC;X3;K20\nC;X4;K0\nC;X5;K0\nC;X6;K25\nC;X7;K300\nC;X8;K1\n"
    "C;Y4;X1;K\"hatw\"\nC;X2;K100\nC;X3;K70\nC;X4;K0\nC;X5;K0\nC;X6;K50\nC;X7;K500\nC;X8;K1\n"
    "C;Y5;X1;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K12\nC;X5;K0\nC;X6;K180\nC;X7;K1500\nC;X8;K1\n"
    "C;Y6;X1;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K12\nC;X5;K0\nC;X6;K140\nC;X7;K2000\nC;X8;K1\n"
    "C;Y7;X1;K\"hpea\"\nC;X2;K75\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K15\nC;X7;K220\nC;X8;K0\nE\n";

static char const mbu_ui_slk[] =
    "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;Y2;X1;K\"hwtw\"\nC;X2;K\"buildings\\human\\HumanTower\\HumanTower\"\n"
    "C;Y3;X1;K\"h000\"\nC;X2;K\"buildings\\human\\HumanTower\\HumanTower\"\n"
    "C;Y4;X1;K\"hatw\"\nC;X2;K\"buildings\\human\\HumanTower\\HumanTower\"\n"
    "C;Y5;X1;K\"htow\"\nC;X2;K\"buildings\\human\\TownHall\\TownHall\"\n"
    "C;Y6;X1;K\"hkee\"\nC;X2;K\"buildings\\human\\TownHall\\TownHall\"\n"
    "C;Y7;X1;K\"hpea\"\nC;X2;K\"units\\human\\Peasant\\Peasant\"\nE\n";

static char const mbu_profile_slk[] =
    "C;Y1;X1;K\"id\"\nC;X2;K\"Trains\"\nC;X3;K\"Upgrade\"\nC;X4;K\"Art\"\n"
    "C;Y2;X1;K\"hwtw\"\nC;X3;K\"hatw\"\nC;X4;K\"BTNHumanWatchTower.blp\"\n"
    "C;Y3;X1;K\"h000\"\nC;X3;K\"hatw\"\nC;X4;K\"BTNHumanWatchTower.blp\"\n"
    "C;Y4;X1;K\"hatw\"\nC;X4;K\"BTNHumanArcaneTower.blp\"\n"
    "C;Y5;X1;K\"htow\"\nC;X2;K\"hpea\"\nC;X3;K\"hkee\"\nC;X4;K\"BTNTownHall.blp\"\n"
    "C;Y6;X1;K\"hkee\"\nC;X4;K\"BTNKeep.blp\"\n"
    "C;Y7;X1;K\"hpea\"\nC;X4;K\"BTNPeasant.blp\"\nE\n";

static char const mbu_profile_txt[] =
    "[hwtw]\nName=Scout Tower\nArt=BTNHumanWatchTower.blp\nUpgrade=hatw\n"
    "[h000]\nName=Custom Tower\nArt=BTNHumanWatchTower.blp\nUpgrade=hatw\n"
    "[hatw]\nName=Arcane Tower\nArt=BTNHumanArcaneTower.blp\nButtonpos=2,2\nHotkey=N\nTip=Upgrade to Arcane Tower\n"
    "[htow]\nName=Town Hall\nArt=BTNTownHall.blp\nUpgrade=hkee\nTrains=hpea\n"
    "[hkee]\nName=Keep\nArt=BTNKeep.blp\nButtonpos=0,2\nHotkey=U\nTip=Upgrade to Keep\n"
    "[hpea]\nName=Peasant\nArt=BTNPeasant.blp\nButtonpos=0,0\nHotkey=P\nTip=Train Peasant\n"
    "[CmdCancelBuild]\nArt=BTNCancel.blp\nButtonpos=3,2\nTip=Cancel\n"
    "[CmdCancel]\nArt=BTNCancel.blp\nButtonpos=3,2\nTip=Cancel\n"
    "[Errors]\nNogold=Not enough gold.\nNolumber=Not enough lumber.\n";

typedef struct {
    int32_t last_byte;
    int32_t layer;
    uint32_t consoles[MAX_CLIENTS];
    uint32_t commandbars[MAX_CLIENTS];
    uint32_t portraits[MAX_CLIENTS];
    uint32_t errors;
    uint32_t sounds;
    char error_text[80];
    uint32_t btn_count;
    char btn_onclick[12][32];
    bool btn_has_onclick[12];
} mbuCapture_t;

static mbuCapture_t mbu_cap;

static void mbu_reset_capture(void) {
    memset(&mbu_cap, 0, sizeof(mbu_cap));
    mbu_cap.last_byte = mbu_cap.layer = -1;
}

static void mbu_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && data) {
        int32_t const byte = *(int32_t const *)data;
        if (mbu_cap.last_byte == svc_layout) {
            mbu_cap.layer = byte;
            if (byte == LAYER_COMMANDBAR) mbu_cap.btn_count = 0;
        }
        if (mbu_cap.last_byte == -1 && byte == svc_sound) mbu_cap.sounds++;
        mbu_cap.last_byte = byte;
        return;
    }
    if (type != PF_UIFRAME || !data) return;
    uiFrame_t const *f = data;
    if (mbu_cap.layer == WC3_LAYER_COMMAND_ERROR && f->text && *f->text) {
        strlcpy(mbu_cap.error_text, f->text, sizeof(mbu_cap.error_text));
    } else if (mbu_cap.layer == LAYER_COMMANDBAR && f->flags.type == FT_COMMANDBUTTON && mbu_cap.btn_count < 12) {
        uint32_t const idx = mbu_cap.btn_count++;
        mbu_cap.btn_has_onclick[idx] = f->onclick && *f->onclick;
        strlcpy(mbu_cap.btn_onclick[idx], f->onclick ? f->onclick : "", sizeof(mbu_cap.btn_onclick[idx]));
    }
}

static void mbu_unicast(edict_t *clent) {
    uint32_t const p = clent && clent->client ? clent->client->ps.number : MAX_CLIENTS;
    if (p < MAX_CLIENTS) {
        if (mbu_cap.layer == LAYER_CONSOLE) mbu_cap.consoles[p]++;
        else if (mbu_cap.layer == LAYER_COMMANDBAR) mbu_cap.commandbars[p]++;
        else if (mbu_cap.layer == LAYER_PORTRAIT) mbu_cap.portraits[p]++;
        else if (mbu_cap.layer == WC3_LAYER_COMMAND_ERROR && mbu_cap.error_text[0]) mbu_cap.errors++;
    }
    mbu_cap.layer = mbu_cap.last_byte = -1;
}

static bool mbu_card_has_onclick(cstring_t onclick) {
    FOR_LOOP(i, mbu_cap.btn_count) {
        if (mbu_cap.btn_has_onclick[i] && !strcmp(mbu_cap.btn_onclick[i], onclick)) return true;
    }
    return false;
}

static uint32_t mbu_card_disabled_buttons(void) {
    uint32_t n = 0;
    FOR_LOOP(i, mbu_cap.btn_count) if (!mbu_cap.btn_has_onclick[i]) n++;
    return n;
}

typedef struct {
    struct game_import saved_gi;
    slkTestData_t *bal_rows, *ui_rows, *prof_rows;
    slkTestData_t *old_bal, *old_ui, *old_prof;
    bool old_connected[2];
} mbuFixture_t;

static mbuFixture_t mbu_begin(void) {
    mbuFixture_t f;
    memset(&f, 0, sizeof(f));
    reset_entities();
    setup_test_world();
    f.saved_gi = gi;
    gi.Write = mbu_write;
    gi.unicast = mbu_unicast;
    f.bal_rows = parse_slk_string(mbu_balance_slk);
    f.ui_rows = parse_slk_string(mbu_ui_slk);
    f.prof_rows = parse_slk_string(mbu_profile_slk);
    f.old_bal = G_SetSLKRows("UnitBalance", f.bal_rows);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui_rows);
    f.old_prof = G_SetProfileRows(f.prof_rows);
    T_ASSERT(G_TestPushAbilityConfig(mbu_profile_txt));
    FOR_LOOP(i, 2) {
        f.old_connected[i] = game.clients[i].connected;
        game.clients[i].connected = true;
        memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    }
    level.events.read = level.events.write = 0;
    mbu_reset_capture();
    return f;
}

static void mbu_end(mbuFixture_t *f) {
    FOR_LOOP(i, 2) game.clients[i].connected = f->old_connected[i];
    G_CommandErrorReset();
    G_TestPopAbilityConfig();
    G_SetProfileRows(f->old_prof);
    free_slk_rows(f->prof_rows);
    free_slk_rows(G_SetSLKRows("UnitUI", f->old_ui));
    free_slk_rows(G_SetSLKRows("UnitBalance", f->old_bal));
    free_slk_rows(f->old_ui);
    free_slk_rows(f->old_bal);
    free_slk_rows(f->ui_rows);
    free_slk_rows(f->bal_rows);
    gi = f->saved_gi;
    reset_entities();
    setup_test_world();
}

static edict_t *mbu_building(uint32_t player, uint32_t class_id, float x, UnitProfile_t const *profile) {
    edict_t *e = alloc_test_unit(class_id, x, 0.0f);
    e->s.player = player;
    e->s.flags |= EF_BUILDING;
    e->runtime.flags |= UNIT_BALANCE_BUILDING;
    e->data.UnitProfile = profile;
    return e;
}

static uint32_t mbu_count_events(uint32_t type) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type) n++;
    return n;
}

TEST(wc3_multi_building_upgrade, all_identical_selected_buildings_upgrade_and_cancel_with_single_refresh) {
    static UnitProfile_t const tower_profile = { .upgrade = "hatw", .art = "BTNHumanWatchTower.blp" };
    mbuFixture_t f = mbu_begin();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    edict_t *t[3];

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    FOR_LOOP(i, 3) {
        t[i] = mbu_building(0, MBU_TOWER, (float)i * 256.0f, &tower_profile);
        G_SelectEntity(client, t[i]);
    }

    mbu_reset_capture();
    level.events.read = level.events.write = 0;
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });

    FOR_LOOP(i, 3) {
        T_ASSERT(G_BuildingUpgradeActive(t[i]));
        if (G_BuildingUpgradeActive(t[i])) T_EQ(G_GetResearch(t[i])->upgrade, MBU_ARCANE);
    }
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 790);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 850);
    T_EQ(G_GetPlayerTechInProgress(client, MBU_ARCANE), 3);
    T_EQ(mbu_count_events(EVENT_PLAYER_UNIT_UPGRADE_START), 3);
    T_EQ(mbu_cap.errors, 0);
    T_EQ(mbu_cap.consoles[0], 1);
    T_EQ(mbu_cap.commandbars[0], 1);
    T_EQ(mbu_cap.portraits[0], 1);
    T_ASSERT(!mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(mbu_card_has_onclick("button CmdCancelBuild"));

    mbu_reset_capture();
    level.events.read = level.events.write = 0;
    CMD_CancelCommand(clent);

    FOR_LOOP(i, 3) T_ASSERT(!G_BuildingUpgradeActive(t[i]));
    T_EQ(G_GetPlayerTechInProgress(client, MBU_ARCANE), 0);
    T_EQ(mbu_count_events(EVENT_PLAYER_UNIT_UPGRADE_CANCEL), 3);
    T_EQ(mbu_cap.consoles[0], 1);
    T_EQ(mbu_cap.commandbars[0], 1);
    T_EQ(mbu_cap.portraits[0], 1);
    T_ASSERT(mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(!mbu_card_has_onclick("button CmdCancelBuild"));

    mbu_end(&f);
}

TEST(wc3_multi_building_upgrade, partial_affordability_upgrades_prefix_silently_and_keeps_card_clickable) {
    static UnitProfile_t const tower_profile = { .upgrade = "hatw", .art = "BTNHumanWatchTower.blp" };
    mbuFixture_t f = mbu_begin();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    edict_t *t[5];

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 210; /* enough for 3 of 5 */
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;
    FOR_LOOP(i, 5) {
        t[i] = mbu_building(0, MBU_TOWER, (float)i * 192.0f, &tower_profile);
        G_SelectEntity(client, t[i]);
    }

    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });

    FOR_LOOP(i, 3) T_ASSERT(G_BuildingUpgradeActive(t[i]));
    FOR_LOOP(i, 2) T_ASSERT(!G_BuildingUpgradeActive(t[3 + i]));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 350);
    T_EQ(mbu_cap.errors, 0);
    T_EQ(mbu_cap.sounds, 0);
    T_ASSERT(mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(mbu_card_has_onclick("button CmdCancelBuild"));

    /* Adding gold lets the player upgrade the remaining two without reselecting. */
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });

    FOR_LOOP(i, 5) T_ASSERT(G_BuildingUpgradeActive(t[i]));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 360);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 250);
    T_EQ(mbu_cap.errors, 0);
    T_ASSERT(!mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(mbu_card_has_onclick("button CmdCancelBuild"));

    mbu_end(&f);
}

TEST(wc3_multi_building_upgrade, zero_affordability_reports_error_once) {
    static UnitProfile_t const tower_profile = { .upgrade = "hatw", .art = "BTNHumanWatchTower.blp" };
    mbuFixture_t f = mbu_begin();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    edict_t *t[3];

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;
    FOR_LOOP(i, 3) {
        t[i] = mbu_building(0, MBU_TOWER, (float)i * 256.0f, &tower_profile);
        G_SelectEntity(client, t[i]);
    }

    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });

    FOR_LOOP(i, 3) T_ASSERT(!G_BuildingUpgradeActive(t[i]));
    T_EQ(mbu_cap.errors, 1);
    T_STREQ(mbu_cap.error_text, "Not enough gold.");

    mbu_end(&f);
}

TEST(wc3_multi_building_upgrade, mixed_selection_and_shared_target_upgrade_only_focused_subgroup) {
    static UnitProfile_t const tower_profile = { .upgrade = "hatw", .art = "BTNHumanWatchTower.blp" };
    static UnitProfile_t const hall_profile = { .upgrade = "hkee", .trains = "hpea", .art = "BTNTownHall.blp" };
    mbuFixture_t f = mbu_begin();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    edict_t *t[2], *c[2], *h[2];

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 2000;
    FOR_LOOP(i, 2) {
        t[i] = mbu_building(0, MBU_TOWER, (float)i * 192.0f, &tower_profile);
        c[i] = mbu_building(0, MBU_CUSTOM, 512.0f + (float)i * 192.0f, &tower_profile);
        h[i] = mbu_building(0, MBU_HALL, 1024.0f + (float)i * 384.0f, &hall_profile);
        G_SelectEntity(client, t[i]);
        G_SelectEntity(client, c[i]);
        G_SelectEntity(client, h[i]);
    }

    T_ASSERT(G_FocusSelectedUnit(client, t[0]));
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });
    FOR_LOOP(i, 2) T_ASSERT(G_BuildingUpgradeActive(t[i]));
    FOR_LOOP(i, 2) T_ASSERT(!G_BuildingUpgradeActive(c[i]));
    FOR_LOOP(i, 2) T_ASSERT(!G_BuildingUpgradeActive(h[i]));

    T_ASSERT(G_FocusSelectedUnit(client, h[0]));
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hkee" });
    FOR_LOOP(i, 2) T_ASSERT(G_BuildingUpgradeActive(h[i]));
    FOR_LOOP(i, 2) T_ASSERT(!G_BuildingUpgradeActive(c[i]));

    T_ASSERT(G_FocusSelectedUnit(client, c[0]));
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });
    FOR_LOOP(i, 2) T_ASSERT(G_BuildingUpgradeActive(c[i]));

    mbu_end(&f);
}

TEST(wc3_multi_building_upgrade, mix_of_busy_and_idle_buildings_keeps_card_and_upgrades_idle_peers) {
    static UnitProfile_t const tower_profile = { .upgrade = "hatw", .art = "BTNHumanWatchTower.blp" };
    static UnitProfile_t const hall_profile = { .upgrade = "hkee", .trains = "hpea", .art = "BTNTownHall.blp" };
    mbuFixture_t f = mbu_begin();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    edict_t *t[3], *h[2];

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 2000;
    FOR_LOOP(i, 3) t[i] = mbu_building(0, MBU_TOWER, (float)i * 256.0f, &tower_profile);
    T_ASSERT(G_StartBuildingUpgrade(t[0], MBU_ARCANE));
    FOR_LOOP(i, 3) G_SelectEntity(client, t[i]);
    T_ASSERT(G_FocusSelectedUnit(client, t[0]));

    mbu_reset_capture();
    Get_Commands_f(clent);
    T_ASSERT(mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(mbu_card_has_onclick("button CmdCancelBuild"));

    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });
    FOR_LOOP(i, 3) T_ASSERT(G_BuildingUpgradeActive(t[i]));
    T_EQ(mbu_cap.errors, 0);
    T_ASSERT(!mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(mbu_card_has_onclick("button CmdCancelBuild"));

    /* Hall 0 training a Peasant + Hall 1 idle: Keep button stays enabled and upgrades Hall 1. */
    FOR_LOOP(i, 3) G_DeselectEntity(client, t[i]);
    FOR_LOOP(i, 2) h[i] = mbu_building(0, MBU_HALL, 1024.0f + (float)i * 384.0f, &hall_profile);
    T_ASSERT(SP_TrainUnit(h[0], MBU_PEAS));
    FOR_LOOP(i, 2) G_SelectEntity(client, h[i]);
    T_ASSERT(G_FocusSelectedUnit(client, h[0]));

    mbu_reset_capture();
    Get_Commands_f(clent);
    T_ASSERT(mbu_card_has_onclick("upgrade hkee"));
    T_ASSERT(mbu_card_has_onclick("button CmdCancel"));

    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hkee" });
    T_ASSERT(!G_BuildingUpgradeActive(h[0]));
    T_ASSERT(h[0]->build != NULL);
    T_ASSERT(G_BuildingUpgradeActive(h[1]));
    T_EQ(mbu_cap.errors, 0);
    /* Both halls are now busy (training + upgrading): Keep is disabled, Cancel remains. */
    T_ASSERT(!mbu_card_has_onclick("upgrade hkee"));
    T_ASSERT(mbu_card_disabled_buttons() >= 1);
    T_ASSERT(mbu_card_has_onclick("button CmdCancel"));

    /* Cancel with mixed upgrading + idle towers cancels only the upgrading peers. */
    FOR_LOOP(i, 2) G_DeselectEntity(client, h[i]);
    T_ASSERT(G_CancelBuildingUpgrade(t[2]));
    FOR_LOOP(i, 3) G_SelectEntity(client, t[i]);
    T_ASSERT(G_FocusSelectedUnit(client, t[2]));
    mbu_reset_capture();
    CMD_CancelCommand(clent);
    FOR_LOOP(i, 3) T_ASSERT(!G_BuildingUpgradeActive(t[i]));
    T_EQ(mbu_cap.consoles[0], 1);
    T_EQ(mbu_cap.commandbars[0], 1);
    T_ASSERT(mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(!mbu_card_has_onclick("button CmdCancelBuild"));

    mbu_end(&f);
}

TEST(wc3_multi_building_upgrade, tech_max_allowed_caps_upgrades_silently_and_hides_button) {
    static UnitProfile_t const tower_profile = { .upgrade = "hatw", .art = "BTNHumanWatchTower.blp" };
    mbuFixture_t f = mbu_begin();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    edict_t *t[4];

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 2000;
    G_SetPlayerTechMaxAllowed(client, MBU_ARCANE, 2);
    FOR_LOOP(i, 4) {
        t[i] = mbu_building(0, MBU_TOWER, (float)i * 256.0f, &tower_profile);
        G_SelectEntity(client, t[i]);
    }

    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });

    T_ASSERT(G_BuildingUpgradeActive(t[0]));
    T_ASSERT(G_BuildingUpgradeActive(t[1]));
    T_ASSERT(!G_BuildingUpgradeActive(t[2]));
    T_ASSERT(!G_BuildingUpgradeActive(t[3]));
    T_EQ(mbu_cap.errors, 0);
    T_ASSERT(!mbu_card_has_onclick("upgrade hatw"));
    T_ASSERT(mbu_card_has_onclick("button CmdCancelBuild"));

    mbu_end(&f);
}

TEST(wc3_multi_building_upgrade, shared_control_only_upgrades_spendable_buildings) {
    static UnitProfile_t const tower_profile = { .upgrade = "hatw", .art = "BTNHumanWatchTower.blp" };
    mbuFixture_t f = mbu_begin();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *p0 = &game.clients[0];
    gameClient_t *p1 = &game.clients[1];
    edict_t *own, *ally;

    p0->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    p0->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;
    p1->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    p1->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;
    G_SetPlayerAlliance(&p1->ps, &p0->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&p0->ps, &p1->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&p1->ps, &p0->ps, ALLIANCE_SHARED_CONTROL, true);

    own = mbu_building(0, MBU_TOWER, 0.0f, &tower_profile);
    ally = mbu_building(1, MBU_TOWER, 256.0f, &tower_profile);
    G_SelectEntity(p0, own);
    G_SelectEntity(p0, ally);

    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });
    T_ASSERT(G_BuildingUpgradeActive(own));
    T_ASSERT(!G_BuildingUpgradeActive(ally));
    T_EQ(p0->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 430);
    T_EQ(p1->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 500);

    G_SetPlayerAlliance(&p1->ps, &p0->ps, ALLIANCE_SHARED_ADVANCED_CONTROL, true);
    mbu_reset_capture();
    G_ClientCommand(clent, 2, (cstring_t[]){ "upgrade", "hatw" });
    T_ASSERT(G_BuildingUpgradeActive(ally));
    T_EQ(p1->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 430);
    T_EQ(mbu_cap.commandbars[0], 1);
    T_EQ(mbu_cap.portraits[0], 1);
    T_EQ(mbu_cap.consoles[1], 1);

    mbu_end(&f);
}
#endif
