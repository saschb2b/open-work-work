/* A LAN guest may already have the selected map, or may still need to download it (#1046). */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
void test_lobby_picture(bool hide);
void test_lobby_picture_free(void);

static void mld_refresh(void) {}
static uint32_t mld_games;
static uint32_t mld_count(void) { return mld_games; }
static bool mld_server(uint32_t index, menuLanGame_t *out) {
    static cstring_t const maps[] = { "Maps/Download/Missing.w3m", "Maps/SlotList-plain.w3m", "Maps/Pictures.w3x" };
    if (index >= mld_count()) return false;
    *out = (menuLanGame_t){ .hostname = "Game", .players = 1, .maxPlayers = 28, .slots = 4 };
    out->options = index ? WC3_MAP_RANDOM_RACES | WC3_MAP_REFEREES : WC3_GAME_OPTIONS_DEFAULT;
    snprintf(out->address, sizeof(out->address), "192.0.2.%u:6112", index + 1);
    strlcpy(out->mapname, maps[index], sizeof(out->mapname));
    return true;
}

TEST(menu_lan_details, selected_map_uses_local_data_or_unknown_fields) {
    menuImport_t saved = mi;
    test_glue_setup();
    test_lobby_picture(false);
    mld_games = 3;
    mi.LAN_RefreshServers = mld_refresh;
    mi.LAN_NumServers = mld_count;
    mi.LAN_Server = mld_server;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    frameDef_t *pane = UI_FindChildFrame(UI_FindFrame("LocalMultiplayerJoin"), "MapInfoPaneContainer");
    frameDef_t *image = UI_FindChildFrame(pane, "MinimapImage");
    frameDef_t *players = UI_FindChildFrame(pane, "SuggestedPlayersValue");
    frameDef_t *size = UI_FindChildFrame(pane, "MapSizeValue");
    frameDef_t *tiles = UI_FindChildFrame(pane, "MapTilesetValue");
    frameDef_t *badge = UI_FindChildFrame(pane, "MaxPlayersValue");
    frameDef_t *title = UI_FindChildFrame(pane, "MapNameValue");

    Cmd_ExecuteString("menu_lan_select 1");
    test_glue_tick(100);
    T_STREQ(players->Text, "2");
    T_STREQ(size->Text, "Tiny");
    T_STREQ(tiles->Text, "Lordaeron Summer");
    T_STREQ(badge->Text, "2");

    Cmd_ExecuteString("menu_lan_select 2");
    T_ASSERT(!image->hidden);
    T_STREQ(UI_TextureName(image->Texture.Image), "Maps\\Pictures.w3x\\war3mapPreview.tga");
    Cmd_ExecuteString("menu_lan_select 0");
    test_glue_tick(100);
    T_STREQ(title->Text, "Missing.w3m");
    T_STREQ(players->Text, UI_GetString("UNKNOWNMAP_SUGGESTEDPLAYERS"));
    T_STREQ(size->Text, UI_GetString("UNKNOWNMAP_MAPSIZE"));
    T_STREQ(tiles->Text, UI_GetString("UNKNOWNMAP_TILESET"));
    T_ASSERT(!image->hidden);
    T_STREQ(UI_TextureName(image->Texture.Image), BZ_MAP_UNKNOWN);
    Cmd_ExecuteString("menu_lan_select 2");
    T_STREQ(title->Text, "Game");
    T_STREQ(UI_TextureName(image->Texture.Image), "Maps\\Pictures.w3x\\war3mapPreview.tga");
    Cmd_ExecuteString("menu_ingame");
    test_lobby_picture_free();
    mi = saved;
}

static uint32_t mld_joined;
static void mld_connect(uint32_t index) { mld_joined = index; }

TEST(menu_lan_details, join_requires_a_choice_and_keys_follow_the_selected_game) {
    menuImport_t saved = mi;
    test_glue_setup();
    mld_games = 3;
    mld_joined = UINT32_MAX;
    mi.LAN_RefreshServers = mld_refresh;
    mi.LAN_NumServers = mld_count;
    mi.LAN_Server = mld_server;
    mi.LAN_ConnectServer = mld_connect;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    frameDef_t *root = UI_FindFrame("LocalMultiplayerJoin");
    frameDef_t *box = UI_FindChildFrame(UI_FindChildFrame(root, "GameListContainer"), "MapListBox");
    uiMapListState_t const *list = box->MapListControl.State;
    T_ASSERT(list->selected >= list->count);
    T_ASSERT(UI_FindChildFrame(root, "AdvancedOptionsContainer")->hidden);
    T_ASSERT(!(UI_FindFrame("JoinButton")->ui_flags & UIFLAG_DISABLED));
    lanJoinScreen.key_event(141, true); /* Down before choosing a game */
    T_ASSERT(list->selected >= list->count);
    Cmd_ExecuteString("menu_lan_join");
    T_EQ(mld_joined, UINT32_MAX);
    frameDef_t *dialog = UI_FindFrame("DialogWar3");
    T_ASSERT(dialog && !dialog->hidden);
    if (dialog) T_STREQ(UI_FindChildFrame(dialog, "DialogText")->Text, "Fixture select a game");
    Cmd_ExecuteString("menu_multiplayer");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_select 0");
    lanJoinScreen.key_event(141, true); /* Down */
    T_EQ(list->selected, 1u);
    test_glue_tick(2200);
    T_EQ(list->selected, 1u);
    lanJoinScreen.key_event(140, true); /* Up */
    T_EQ(list->selected, 0u);
    lanJoinScreen.key_event(147, true); /* End */
    T_EQ(list->selected, 2u);
    lanJoinScreen.key_event(146, true); /* Home */
    T_EQ(list->selected, 0u);
    lanJoinScreen.key_event(141, true);
    lanJoinScreen.key_event(13, true);
    T_EQ(mld_joined, 1u);
    mld_games = 1;
    test_glue_tick(100);
    T_ASSERT(list->selected >= list->count);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lan_details, host_options_follow_selection_and_clear_when_the_list_empties) {
    menuImport_t saved = mi;
    test_glue_setup();
    mld_games = 2;
    mi.LAN_RefreshServers = mld_refresh;
    mi.LAN_NumServers = mld_count;
    mi.LAN_Server = mld_server;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    frameDef_t *root = UI_FindFrame("LocalMultiplayerJoin");
    frameDef_t *pane = UI_FindChildFrame(root, "AdvancedOptionsContainer");
    frameDef_t *lock = UI_FindChildFrame(pane, "LockTeamsValue");
    frameDef_t *random = UI_FindChildFrame(pane, "RandomRacesValue");
    frameDef_t *obs = UI_FindChildFrame(pane, "ObserversValue");
    Cmd_ExecuteString("menu_lan_select 0");
    T_ASSERT(!pane->hidden);
    T_STREQ(lock ? lock->Text : "", "Fixture Yes");
    T_STREQ(random ? random->Text : "", "Fixture No");
    Cmd_ExecuteString("menu_lan_select 1");
    T_STREQ(lock ? lock->Text : "", "Fixture No");
    T_STREQ(random ? random->Text : "", "Fixture Yes");
    T_STREQ(obs ? obs->Text : "", UI_GetString("REFEREES"));
    mld_games = 0;
    test_glue_tick(100);
    T_ASSERT(pane->hidden);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
