/* test_menu_lobby_force_header.c — clicking a lobby team/force header switches teams or cycles open slots (issue
 * #2766). Measured in retail 1.29.2 (2026-12-17) on (10)ExtremeCandyWar2004 and (4)WarChasers: hovering a force or
 * Observers: header highlights its text white (StandardLabelTextTemplate's FontHighlightColor); clicking another
 * header moves the player to that group's first open slot, clicking the own header cycles to its next open slot
 * (wrapping), full forces refuse silently, countdown locks moves, and single-player Custom Game moves locally. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MLFH_MAP "Maps\\SlotList-forces.w3m" // Defenders: two User slots; Spawns: two Computer slots
#define MLFH_PICKS (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP | LOBBY_PICK_SEAT)
#define MLFH_WATCH_PICKS (MLFH_PICKS | LOBBY_PICK_OBSERVE)

static cstring_t (*mlfh_cvar)(cstring_t name, cstring_t fallback);
static char mlfh_sent[256];

static cstring_t mlfh_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mlfh_cvar(name, fallback);
}
static void mlfh_server_command(cstring_t text) { snprintf(mlfh_sent, sizeof(mlfh_sent), "%s", text); }

static frameDef_t *mlfh_slot_name(uint32_t slot) {
    char row[32];
    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    frameDef_t *popup = UI_FindChildFrame(UI_FindFrame(row), "NameMenu");
    frameDef_t *title = popup ? UI_FindChildFrame(popup, popup->Popup.TitleFrame) : NULL;
    frameDef_t *text = title ? UI_FindChildFrame(title, "StandardPopupMenuTitleTextTemplate") : NULL;
    return text ? text : title;
}

/* Clicks the named header frame through UI_ClickFrame, then executes the queued menu command. */
static cstring_t mlfh_click_header(cstring_t name) {
    char result[256];

    captured_command[0] = '\0';
    mlfh_sent[0] = '\0';
    T_ASSERT(UI_ClickFrame(name, 1, result, sizeof(result)));
    if (captured_command[0]) Cmd_ExecuteString(captured_command);
    return mlfh_sent;
}

/* Host LAN lobby on a forces map: clicking own or other force headers queues menu_game_setup_force and sends
 * lobby_seat, hover highlights text with FontHighlightColor, header stays clear of TeamSetupScrollBar, and countdown
 * locks header clicks. */
TEST(menu_lobby_force_header, host_clicks_force_headers_and_hover_highlights_until_countdown) {
    menuImport_t saved = mi;
    lobbyState_t starting = { .active = true, .map_path = MLFH_MAP, .slot_count = 4, .teams = 2, .local_slot = 0,
        .starting = true, .countdown = 5,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .picks = MLFH_PICKS, .name = "Host" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN,
              .color = 1, .handicap = 100, .picks = MLFH_PICKS, .name = "Open" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_COMPUTER, .team = 1,
              .color = 2, .difficulty = 1, .handicap = 100, .picks = MLFH_PICKS, .name = "Computer (Normal)" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 3, .type = LOBBY_SLOT_OPEN, .team = 1,
              .color = 3, .difficulty = 1, .handicap = 100, .picks = MLFH_PICKS, .name = "Open" },
        } };
    frameDef_t *h0, *h1, *bar;
    rect_t r0, bar_rect, scene;
    drawText_t dt;
    char result[256];

    test_glue_setup();
    mi.ServerCommand = mlfh_server_command;
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_map \"" MLFH_MAP "\"");
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    test_glue_tick(0);

    T_NOT_NULL(h0 = UI_FindFrame("CreateGameForce0"));
    T_NOT_NULL(h1 = UI_FindFrame("CreateGameForce1"));
    T_NOT_NULL(bar = UI_FindFrame("TeamSetupScrollBar"));
    T_ASSERT(UI_FrameCanReceiveClick(h0) && UI_FrameCanReceiveClick(h1));
    T_ASSERT(UI_FrameLaidOutRect(h0, &r0) && UI_FrameLaidOutRect(bar, &bar_rect));
    T_ASSERT(r0.x + r0.w <= bar_rect.x + 0.0001f); /* never steals scrollbar clicks */

    /* Hover turns header text from Font.Color to Font.HighlightColor (white in StandardLabelTextTemplate). */
    dt = UI_FrameText(h0, &r0);
    T_EQ(dt.color.r, h0->Font.Color.r);
    T_EQ(dt.color.g, h0->Font.Color.g);
    T_EQ(dt.color.b, h0->Font.Color.b);
    scene = UI_GetSceneRect();
    size2_t const win = mi.GetRenderer()->GetWindowSize();
    int const px = (int)(((r0.x + r0.w * 0.5f - scene.x) / scene.w) * (float)win.width);
    int const py = (int)(((r0.y + r0.h * 0.5f - scene.y) / scene.h) * (float)win.height);
    M_MouseEvent(MENU_MOUSE_MOVE, px, py, 0, 0);
    T_ASSERT(h0->ui_flags & UIFLAG_HOVERED);
    dt = UI_FrameText(h0, &r0);
    T_EQ(dt.color.r, h0->Font.HighlightColor.r);
    T_EQ(dt.color.g, h0->Font.HighlightColor.g);
    T_EQ(dt.color.b, h0->Font.HighlightColor.b);

    T_STREQ(mlfh_click_header("CreateGameForce0"), "lobby_seat 0\n");
    T_STREQ(mlfh_click_header("CreateGameForce1"), "lobby_seat 1\n");

    /* Start countdown disables header clicks and refuses the command. */
    M_GetAPI(mi).UpdateLobbySetup(&starting);
    test_glue_tick(0);
    T_ASSERT(h0->disabled && !UI_FrameCanReceiveClick(h0));
    T_ASSERT(!UI_ClickFrame("CreateGameForce0", 1, result, sizeof(result)));
    mlfh_sent[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_force 0");
    T_STREQ(mlfh_sent, "");

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* LAN guest on a forces map with Full Observers: clicking force headers and Observers: sends lobby_seat; when on an
 * observer row, clicking a force header returns; a saved lobby (picks == 0) locks every header. */
TEST(menu_lobby_force_header, guest_clicks_force_and_observer_headers_and_saved_lobby_locks) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = MLFH_MAP, .slot_count = 5, .teams = 2, .local_slot = 1,
        .options = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .picks = MLFH_WATCH_PICKS, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceOrc, .color = 1, .handicap = 100, .picks = MLFH_WATCH_PICKS, .name = "Guest" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_COMPUTER, .team = 1,
              .color = 2, .difficulty = 1, .handicap = 100, .picks = MLFH_WATCH_PICKS, .name = "Computer (Normal)" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 3, .type = LOBBY_SLOT_OPEN, .team = 1,
              .color = 3, .difficulty = 1, .handicap = 100, .picks = MLFH_WATCH_PICKS, .name = "Open" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 4, .type = LOBBY_SLOT_OPEN,
              .team = LOBBY_TEAM_OBSERVER, .color = 4, .handicap = 100,
              .picks = LOBBY_PICK_TEAM | LOBBY_PICK_SEAT | LOBBY_PICK_OBSERVE, .name = "Open" },
        } };
    menuExport_t api;
    char result[256];

    test_glue_setup();
    mlfh_cvar = mi.Cvar_String, mi.Cvar_String = mlfh_guest_cvar, mi.ServerCommand = mlfh_server_command;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    test_glue_tick(0);

    T_STREQ(mlfh_click_header("CreateGameForce0"), "lobby_seat 0\n");
    T_STREQ(mlfh_click_header("CreateGameForce1"), "lobby_seat 1\n");
    T_STREQ(mlfh_click_header("CreateGameForce2"), "lobby_seat 255\n");

    /* Seated as observer: clicking a force header returns, clicking Observers: cycles observer rows. */
    state.local_slot = 4;
    state.slots[1].occupied = false, state.slots[1].client = MAX_CLIENTS, state.slots[1].type = LOBBY_SLOT_OPEN;
    state.slots[4].occupied = true, state.slots[4].client = 1, state.slots[4].type = LOBBY_SLOT_HUMAN;
    snprintf(state.slots[4].name, sizeof(state.slots[4].name), "Guest");
    api.UpdateLobbySetup(&state);
    test_glue_tick(0);
    T_STREQ(mlfh_click_header("CreateGameForce0"), "lobby_seat 0\n");
    T_STREQ(mlfh_click_header("CreateGameForce2"), "lobby_seat 255\n");

    /* Saved game lobby locks every row (picks == 0). */
    FOR_LOOP(i, 5) state.slots[i].picks = 0;
    api.UpdateLobbySetup(&state);
    test_glue_tick(0);
    T_ASSERT(!UI_ClickFrame("CreateGameForce0", 1, result, sizeof(result)));
    mlfh_sent[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_force 0");
    T_STREQ(mlfh_sent, "");

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Single-player Custom Game (skirmish) has no server yet: clicking force headers moves local_slot locally to the next
 * open slot of the own force (wrapping) or the first open slot of another force, skipping computers and closed slots. */
TEST(menu_lobby_force_header, skirmish_clicks_force_headers_to_switch_and_cycle_locally) {
    menuImport_t saved = mi;
    char result[256];

    test_glue_setup();
    mi.ServerCommand = mlfh_server_command;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_map \"" MLFH_MAP "\"");
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    /* Open slot 1 (Defenders) and slot 3 (Spawns); slot 2 stays Computer (Normal). */
    Cmd_ExecuteString("menu_game_setup_slot_type 1 0");
    Cmd_ExecuteString("menu_game_setup_slot_type 3 0");
    test_glue_tick(0);

    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "NameMenu")->disabled); /* local slot 0 */
    T_STREQ(mlfh_click_header("CreateGameForce0"), ""); /* skirmish moves locally, sends no server command */
    T_ASSERT(!UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "NameMenu")->disabled);
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "NameMenu")->disabled); /* now local slot 1 */
    T_STREQ(mlfh_slot_name(0)->Text, UI_GetString("OPEN"));

    /* Click Defenders again: wraps back to slot 0. */
    T_STREQ(mlfh_click_header("CreateGameForce0"), "");
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "NameMenu")->disabled);
    T_STREQ(mlfh_slot_name(1)->Text, UI_GetString("OPEN"));

    /* Click Spawns: skips Computer in slot 2, moves to open slot 3. */
    T_STREQ(mlfh_click_header("CreateGameForce1"), "");
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot3"), "NameMenu")->disabled);
    T_STREQ(mlfh_slot_name(0)->Text, UI_GetString("OPEN"));

    /* Close all Defenders slots: clicking Defenders is refused silently, local slot stays 3. */
    Cmd_ExecuteString("menu_game_setup_slot_type 0 1");
    Cmd_ExecuteString("menu_game_setup_slot_type 1 1");
    test_glue_tick(0);
    T_ASSERT(UI_ClickFrame("CreateGameForce0", 1, result, sizeof(result)));
    if (captured_command[0]) Cmd_ExecuteString(captured_command);
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot3"), "NameMenu")->disabled);

    /* Reopen slot 0 and pick Defenders through the team popup too: works locally in skirmish. */
    Cmd_ExecuteString("menu_game_setup_slot_type 0 0");
    Cmd_ExecuteString("menu_game_setup_slot_team 3 0");
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "NameMenu")->disabled);
    T_STREQ(mlfh_slot_name(3)->Text, UI_GetString("OPEN"));

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
