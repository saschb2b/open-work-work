/* test_menu_advanced_options.c — the Advanced Options pane (issue #555) on the custom game and the LAN create screen.
 * Its controls become 1.29.2's map flags (common/game_options.h) and the host publishes them with `lobby_options`
 * beside lobby_config; single player's custom game disables Random Races and Observers, as 1.29.2's does. What the
 * game does with each flag is games/warcraft-3/game/tests/t_lobby_options.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static int mao_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", "Maps\\Transport.w3m");
    return 1;
}

static frameDef_t *mao_pane(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("AdvancedOptionsPane"), name); }

/* Clicks a checkbox until it shows `on`, running the command the click queues as the menu's command buffer would. */
static void mao_set_check(cstring_t name, bool on) {
    frameDef_t *box = mao_pane(name);
    char result[256];
    T_NOT_NULL(box);
    if (!box || box->CheckBox.Checked == on) return;
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame(name, 1, result, sizeof(result)));
    T_ASSERT(!strncmp(captured_command, "menu_advanced_check ", 20));
    Cmd_ExecuteString(captured_command);
    T_EQ(box->CheckBox.Checked, on);
}

/* The options word of the last `lobby_options` line in the captured commands, ~0 when there is none. */
static uint32_t mao_published(void) {
    cstring_t line = NULL;
    for (cstring_t p = captured_command; (p = strstr(p, "lobby_options ")); p++) line = p;
    return line ? (uint32_t)strtoul(line + 14, NULL, 0) : ~0u;
}

static void mao_open_lan_create(void) {
    char result[256];
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("MapInfoButton", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_lan_advanced 1");
    Cmd_ExecuteString(captured_command);
    test_glue_tick(0); /* lays the shown pane out, so its controls take clicks */
}

/* The options live for the process (advanced_options.c), so each test puts the defaults back on the LAN create screen,
 * where every control takes clicks, and leaves the menu as it found it for the suite's later tests. */
static void mao_restore_defaults(void) {
    mao_open_lan_create();
    mao_set_check("LockTeamsCheckBox", true);
    mao_set_check("TeamsTogetherCheckBox", true);
    mao_set_check("AdvSharedControlCheckBox", false);
    mao_set_check("RandomRacesCheckBox", false);
    mao_set_check("RandomHeroCheckBox", false);
    Cmd_ExecuteString("menu_advanced_observers 3"); /* No Observers */
    Cmd_ExecuteString("menu_advanced_visibility 0"); /* Default */
    T_EQ(AdvancedOptions_Bits(), WC3_GAME_OPTIONS_DEFAULT);
    Cmd_ExecuteString("menu_ingame");
}

/* The LAN create screen swaps its map info for the pane and enables all seven options; the host's lobby publishes the
 * options word with its config, so every guest's svc_lobby_setup carries it. */
TEST(menu_advanced_options, lan_create_offers_every_option_and_the_lobby_publishes_them) {
    menuImport_t saved = mi;
    frameDef_t *create;

    test_glue_setup();
    mi.FS_GetFileList = mao_map_list;
    mao_open_lan_create();
    create = UI_FindFrame("LocalMultiplayerCreate");
    T_NOT_NULL(create);
    if (!create) { mi = saved; return; }
    T_ASSERT(UI_FindChildFrame(create, "MapInfoPanel")->hidden);
    T_ASSERT(!UI_FindChildFrame(create, "AdvancedOptionsPanel")->hidden);
    T_ASSERT(UI_FindFrame("AdvancedOptionsPane")->Parent == UI_FindChildFrame(create, "AdvancedOptionsPaneContainer"));
    T_ASSERT(!mao_pane("RandomRacesCheckBox")->disabled);
    T_ASSERT(!mao_pane("ObserversMenu")->disabled);
    T_ASSERT(!mao_pane("MapVisibilityMenu")->disabled);
    mao_set_check("LockTeamsCheckBox", true);
    mao_set_check("TeamsTogetherCheckBox", false);
    mao_set_check("AdvSharedControlCheckBox", false);
    mao_set_check("RandomRacesCheckBox", true);
    mao_set_check("RandomHeroCheckBox", false);
    Cmd_ExecuteString("menu_advanced_observers 1"); /* Observers on Defeat */
    Cmd_ExecuteString("menu_advanced_visibility 3"); /* Always Visible */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(strstr(captured_command, "lobby_config ") < strstr(captured_command, "lobby_options "));
    T_EQ(mao_published(), WC3_MAP_LOCK_ALLIANCE_CHANGES | WC3_MAP_RESOURCE_TRADING_ALLIES_ONLY |
                          WC3_MAP_RANDOM_RACES | WC3_MAP_OBSERVERS_ON_DEATH | WC3_MAP_FOG_ALWAYS_VISIBLE);
    /* Random Races: 1.29.2's lobby shows every race as Random without the popup's arrow, so the host publishes Random
     * (race 0, the fifth number) for each slot and no race can be picked. */
    for (cstring_t p = captured_command; (p = strstr(p, "lobby_slot ")); p++) {
        unsigned v[9] = { 0 };
        T_EQ(sscanf(p, "lobby_slot %u %u %u %u %u %u %u %u %u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7],
                    &v[8]), 9);
        T_EQ(v[4], (unsigned)kPlayerRaceNone);
    }
    /* ... and no guest may pick one either: no slot's lobby_picks mask has the race (issue #572). */
    char *picks = strstr(captured_command, "lobby_picks ");
    T_NOT_NULL(picks);
    if (picks) {
        uint32_t masks = 0;
        strtoul(picks + 12, &picks, 0); /* the team count, then one mask per slot */
        for (; *picks == ' '; masks++) T_EQ(strtoul(picks, &picks, 0) & LOBBY_PICK_RACE, 0);
        T_ASSERT(masks > 0);
    }
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "RaceMenu")->disabled);
    /* The map info button brings the map back. */
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_advanced 0");
    T_ASSERT(!UI_FindChildFrame(create, "MapInfoPanel")->hidden);
    T_ASSERT(UI_FindChildFrame(create, "AdvancedOptionsPanel")->hidden);
    Cmd_ExecuteString("menu_ingame");
    mao_restore_defaults();
    mi = saved;
}

/* Single player's custom game moves the same pane into Skirmish.fdf's container, disables Random Races and Observers
 * and shows them off even when the LAN screen left them on, and its Start creates the lobby with the options. */
TEST(menu_advanced_options, custom_game_drops_the_lan_only_options_and_starts_with_the_rest) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = mao_map_list;
    mao_open_lan_create();
    mao_set_check("RandomRacesCheckBox", true);
    Cmd_ExecuteString("menu_advanced_observers 0"); /* Full Observers */
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_advanced 1");
    test_glue_tick(0);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(UI_FindFrame("AdvancedOptionsPane")->Parent ==
             UI_FindChildFrame(UI_FindFrame("Skirmish"), "AdvancedOptionsPaneContainer"));
    T_ASSERT(mao_pane("RandomRacesCheckBox")->disabled);
    T_ASSERT(!mao_pane("RandomRacesCheckBox")->CheckBox.Checked);
    T_ASSERT(mao_pane("ObserversMenu")->disabled);
    T_STREQ(UI_PopupTitleTextFrame(mao_pane("ObserversMenu"))->Text, "Fixture No Observers");
    mao_set_check("LockTeamsCheckBox", false);
    mao_set_check("TeamsTogetherCheckBox", true);
    mao_set_check("AdvSharedControlCheckBox", true);
    mao_set_check("RandomHeroCheckBox", true);
    Cmd_ExecuteString("menu_advanced_visibility 2"); /* Map Explored */
    Cmd_ExecuteString("menu_lan_select 0");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_start");
    T_ASSERT(strstr(captured_command, "lobby_start_local ") < strstr(captured_command, "lobby_options "));
    T_ASSERT(strstr(captured_command, "lobby_options ") < strstr(captured_command, "map \""));
    T_EQ(mao_published(), WC3_MAP_TEAMS_TOGETHER | WC3_MAP_SHARED_ADVANCED_CONTROL | WC3_MAP_RANDOM_HERO |
                          WC3_MAP_FOG_MAP_EXPLORED);
    mao_restore_defaults();
    mi = saved;
}

/* A popup row out of range changes nothing. */
TEST(menu_advanced_options, popup_rows_out_of_range_are_refused) {
    menuImport_t saved = mi;
    uint32_t before;

    test_glue_setup();
    mi.FS_GetFileList = mao_map_list;
    mao_open_lan_create();
    before = AdvancedOptions_Bits();
    Cmd_ExecuteString("menu_advanced_observers 4");
    Cmd_ExecuteString("menu_advanced_visibility 9");
    Cmd_ExecuteString("menu_advanced_check 6"); /* past the five checkboxes and Join In Progress */
    T_EQ(AdvancedOptions_Bits(), before);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
