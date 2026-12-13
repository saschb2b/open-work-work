/* test_menu_lobby_team_popup.c — the lobby's team popup (issue #1204). PlayerSlot.fdf's TeamButton is a BUTTON, and
 * retail 1.29.2 opens a list of the teams under it (measured on WarChasers and Extreme Candy War 2004: "Team 1",
 * "Team 2", the player's own force among them); the screen used to step to the next team on each click, which could
 * not pick the own force while another had room. The list is a menu the button owns (Popup.MenuFrame); its rows
 * carry the team, the observers' last where the player may watch. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MTP_MAP "Maps\\SlotList-forces.w3m" // Defenders: two User slots; Spawns: two Computer slots

static char mtp_sent[256];
static cstring_t (*mtp_cvar)(cstring_t name, cstring_t fallback);

static cstring_t mtp_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mtp_cvar(name, fallback);
}

static void mtp_server_command(cstring_t text) { snprintf(mtp_sent, sizeof(mtp_sent), "%s", text); }
static frameDef_t *mtp_button(uint32_t slot) {
    char row[32];
    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    return UI_FindChildFrame(UI_FindFrame(row), "TeamButton");
}
static frameDef_t *mtp_menu(uint32_t slot) {
    frameDef_t *button = mtp_button(slot);
    return button ? UI_PopupMenuFrame(button) : NULL;
}

/* Clicks the menu's row as a player would and returns the command the click queued. */
static cstring_t mtp_pick_row(frameDef_t const *menu, uint32_t item) {
    float const border = menu->Menu.Border > 0.0f ? menu->Menu.Border : 0.006f;
    float const height = menu->Menu.Item.Height > 0.0f ? menu->Menu.Item.Height : 0.014f;
    rect_t rect = { 0 };

    T_ASSERT(UI_FrameLaidOutRect(menu, &rect));
    captured_command[0] = '\0';
    UI_PopupSelectItem(rect.x + rect.w / 2, rect.y + border + height * ((float)item + 0.5f));
    return captured_command;
}

/* The host's own row on the forces map: the button opens the list of both forces under it, a row asks the server for
 * a seat in its force, and the list closes. A computer's button opens nothing. */
TEST(menu_lobby_team_popup, the_team_button_lists_the_forces_and_a_row_picks_one) {
    menuImport_t saved = mi;
    frameDef_t *menu;
    rect_t button, list;

    test_glue_setup();
    mi.ServerCommand = mtp_server_command;
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_map \"" MTP_MAP "\"");
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_NOT_NULL(menu = mtp_menu(0));
    if (!menu) {
        mi = saved;
        return;
    }
    T_STREQ(mtp_button(0)->OnClick, "menu_game_setup_slot_team_menu 0");
    T_ASSERT(!UI_HasActivePopup());
    Cmd_ExecuteString(mtp_button(0)->OnClick);
    T_ASSERT(UI_HasActivePopup());
    T_EQ(menu->Menu.ItemCount, 2);
    T_STREQ(menu->Menu.Items[0].text, "Fixture Team 1");
    T_STREQ(menu->Menu.Items[1].text, "Fixture Team 2");
    T_EQ(menu->Menu.Items[1].value, 1);
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(!menu->hidden);
    T_ASSERT(UI_FrameLaidOutRect(mtp_button(0), &button) && UI_FrameLaidOutRect(menu, &list));
    T_FEQ(list.y, button.y + button.h, 0.0001f); /* under the button, as wide as it */
    T_FEQ(list.w, button.w, 0.0001f);
    T_STREQ(mtp_pick_row(menu, 1), "menu_game_setup_slot_team 0 1");
    T_ASSERT(!UI_HasActivePopup());
    mtp_sent[0] = '\0';
    Cmd_ExecuteString(captured_command);
    T_STREQ(mtp_sent, "lobby_seat 1\n");
    /* The own force is a row of its own: the server gives the next open slot of it. */
    Cmd_ExecuteString(mtp_button(0)->OnClick);
    T_STREQ(mtp_pick_row(menu, 0), "menu_game_setup_slot_team 0 0");
    /* A second click on the button closes the list; a computer's button opens none. */
    Cmd_ExecuteString(mtp_button(0)->OnClick);
    Cmd_ExecuteString(mtp_button(0)->OnClick);
    T_ASSERT(!UI_HasActivePopup());
    Cmd_ExecuteString("menu_game_setup_slot_team_menu 2");
    T_ASSERT(!UI_HasActivePopup());
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(menu->hidden);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A guest who may watch: its list holds both forces and the observers last, whose row asks for an observer row. */
TEST(menu_lobby_team_popup, a_guest_who_may_watch_lists_the_observers_last) {
    menuImport_t saved = mi;
    uint32_t const picks = LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_HANDICAP | LOBBY_PICK_SEAT |
                           LOBBY_PICK_OBSERVE;
    lobbyState_t state = { .active = true, .map_path = MTP_MAP, .slot_count = 4, .teams = 2, .local_slot = 1,
        .options = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .picks = picks, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceOrc, .color = 1, .handicap = 90, .picks = picks, .name = "Guest" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_OPEN, .team = 1,
              .color = 2, .difficulty = 1, .handicap = 100, .picks = picks, .name = "Open" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 3, .type = LOBBY_SLOT_OPEN, .team = 1,
              .color = 3, .difficulty = 1, .handicap = 100, .picks = picks, .name = "Open" },
        } };
    frameDef_t *menu;

    test_glue_setup();
    mtp_cvar = mi.Cvar_String, mi.Cvar_String = mtp_guest_cvar, mi.ServerCommand = mtp_server_command;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    M_GetAPI(mi).UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    Cmd_ExecuteString("menu_game_setup_slot_team_menu 0"); /* the host's row is not the guest's */
    T_ASSERT(!UI_HasActivePopup());
    Cmd_ExecuteString("menu_game_setup_slot_team_menu 1");
    T_ASSERT(UI_HasActivePopup());
    T_NOT_NULL(menu = mtp_menu(1));
    T_EQ(menu ? menu->Menu.ItemCount : 0, 3);
    T_EQ(menu ? menu->Menu.Items[2].value : 0, LOBBY_TEAM_OBSERVER);
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    if (menu) T_STREQ(mtp_pick_row(menu, 2), "menu_game_setup_slot_team 1 255");
    mtp_sent[0] = '\0';
    Cmd_ExecuteString(captured_command);
    T_STREQ(mtp_sent, "lobby_seat 255\n");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
