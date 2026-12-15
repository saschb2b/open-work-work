#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/command_card_refresh.h"

static char const acc_ability_rows[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"checkDep\"\nC;X4;K\"levels\"\n"
    "C;Y2;X1;K\"Ashm\"\nC;X2;K\"Ashm\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y3;X1;K\"Aco2\"\nC;X2;K\"Acoi\"\nC;X3;K1\nC;X4;K1\nE\n";
static char const acc_upgrade_rows[] =
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
    "C;Y2;X1;K\"Reht\"\nC;X2;K1\nE\n";
static char const acc_config[] =
    "[Ashm]\nArt=BTNAmbush.blp\nButtonpos=2,1\nTip=Hide\n"
    "[Aco2]\nArt=BTNHippogriffRider.blp\nButtonpos=0,2\nTip=Mount Hippogryph\nRequires=Reht\n"
    "[Aegr]\nArt=PASBTNElunesBlessing.blp\nButtonpos=1,2\nTip=Elune's Grace\n";

static unsigned acc_hide_count;
static bool acc_hide_clickable;

static void acc_read_frame(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_COMMANDBUTTON ||
        !frame->tooltip || !strstr(frame->tooltip, "Hide")) return;
    ++acc_hide_count;
    acc_hide_clickable = frame->onclick != NULL;
}

static void acc_unicast(edict_t *ent) { (void)ent; }

static void acc_check_slot(edict_t *archer, cstring_t code, uint8_t x, uint8_t y,
                           bool disabled, bool indicator) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(archer, buttons, sizeof(buttons) / sizeof(*buttons));
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, code)) {
        T_EQ(buttons[i].x, x);
        T_EQ(buttons[i].y, y);
        T_EQ(buttons[i].disabled, disabled);
        T_EQ(buttons[i].indicator, indicator);
        T_ASSERT(!buttons[i].indicator_dimmed);
        return;
    }
    T_ASSERT(false);
}

TEST(wc3_archer_command_card, keeps_elunes_grace_and_tracks_hide_at_dusk_and_dawn) {
    static UnitAbilities_t const abilities = { .abilList = "Aco2,Ashm,Aegr" };
    cstring_t const tables[] = { "AbilityData", "UpgradeData" };
    slkTestData_t *rows[] = { parse_slk_string(acc_ability_rows), parse_slk_string(acc_upgrade_rows) };
    slkTestData_t *old[sizeof(tables) / sizeof(*tables)];
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    setup_test_world();
    timeOfDay_t const old_clock = level.timeofday;
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    bool const was_connected = client->connected;
    uint32_t const tech = FS_SLKKey("Reht");
    client->connected = true;
    gi.Write = acc_read_frame;
    gi.unicast = acc_unicast;
    FOR_LOOP(i, sizeof(tables) / sizeof(*tables)) old[i] = G_SetSLKRows(tables[i], rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(acc_config));
    G_SetPlayerTechResearched(client, tech, 0);
    edict_t *archer = alloc_test_unit(FS_SLKKey("earc"), 0, 0);
    archer->s.player = client->ps.number;
    archer->data.UnitAbilities = &abilities;
    G_SelectEntity(client, archer);

    G_SetTimeOfDay(12.0f);
    G_UpdateTimeOfDay();
    acc_check_slot(archer, "Aegr", 1, 2, true, true);
    acc_check_slot(archer, "Aco2", 0, 2, true, false);
    acc_check_slot(archer, "Ashm", 2, 1, true, false);
    acc_hide_count = 0;
    Get_Commands_f(clent);
    T_EQ(acc_hide_count, 1);
    T_ASSERT(!acc_hide_clickable);

    G_SetTimeOfDay(22.0f);
    G_UpdateTimeOfDay();
    G_UpdateClientCommandCards();
    T_EQ(acc_hide_count, 2);
    T_ASSERT(acc_hide_clickable);
    T_EQ(G_GetMainSelectedUnit(client), archer);

    G_SetTimeOfDay(8.0f);
    G_UpdateTimeOfDay();
    G_UpdateClientCommandCards();
    T_EQ(acc_hide_count, 3);
    T_ASSERT(!acc_hide_clickable);
    G_UpdateClientCommandCards();
    T_EQ(acc_hide_count, 3);

    G_SetPlayerTechResearched(client, tech, 1);
    acc_check_slot(archer, "Aco2", 0, 2, false, false);
    G_SetPlayerTechResearched(client, tech, 0);
    G_DeselectEntity(client, archer);
    Get_Commands_f(clent);
    client->connected = was_connected;
    level.timeofday = old_clock;
    G_TestPopAbilityConfig();
    gi.Write = old_write;
    gi.unicast = old_unicast;
    reset_entities();
    FOR_LOOP(i, sizeof(tables) / sizeof(*tables)) {
        free_slk_rows(G_SetSLKRows(tables[i], old[i]));
        free_slk_rows(old[i]);
    }
}
#endif
