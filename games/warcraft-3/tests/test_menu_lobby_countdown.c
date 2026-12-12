/* test_menu_lobby_countdown.c — the lobby screen draws the server's start countdown (issue #517) as retail 1.29.2's
 * does: one TIMER_COUNTDOWN chat line and ChatroomTimerTick per step, Start and the slots locked from Start, Cancel
 * (and Escape) from the BZ_LOBBY_COUNTDOWN_CANCEL_LOCK line, the race popups from BZ_LOBBY_COUNTDOWN_RACE_LOCK. The
 * screen only shows what svc_lobby_setup says; the server's side is test_server_lobby_countdown.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static uint32_t mlc_ticks;
static void mlc_play_sound(cstring_t name) { if (!strcmp(name, "ChatroomTimerTick")) mlc_ticks++; }

static uint32_t mlc_count(cstring_t text, cstring_t needle) {
    uint32_t n = 0;
    for (cstring_t p = text; p && (p = strstr(p, needle)); p += strlen(needle)) n++;
    return n;
}

static bool mlc_disabled(frameDef_t const *row, cstring_t child) {
    frameDef_t const *frame = UI_FindChildFrame((frameDef_t *)row, child);
    return frame && frame->disabled;
}

TEST(menu_lobby_countdown, the_screen_draws_each_step_and_locks_as_retail) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2, .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .name = "Host" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_COMPUTER,
              .race = kPlayerRaceOrc, .team = 1, .color = 1, .difficulty = 1, .handicap = 100, .name = "Computer" },
        } };
    menuExport_t api;
    frameDef_t *chat, *start, *cancel, *row;

    test_glue_setup();
    mi.PlaySoundByName = mlc_play_sound;
    mlc_ticks = 0;
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    start = UI_FindFrame("StartGameButton");
    cancel = UI_FindFrame("CancelButton");
    row = UI_FindFrame("CreateGamePlayerSlot1");
    T_NOT_NULL(start); T_NOT_NULL(cancel); T_NOT_NULL(row);
    T_ASSERT(!start->disabled);
    T_ASSERT(!mlc_disabled(row, "NameMenu"));

    /* Start: everything but the races and Cancel locks, and no line yet. */
    state.starting = true;
    api.UpdateLobbySetup(&state);
    test_glue_tick(16);
    chat = UI_FindFrame("GameSetupChatText");
    T_NOT_NULL(chat);
    /* retail's white base, not the template's gold: the line's |R draws the number white */
    T_ASSERT(chat && chat->Font.Color.r == 255 && chat->Font.Color.g == 255 && chat->Font.Color.b == 255);
    T_ASSERT(start->disabled);
    T_ASSERT(mlc_disabled(row, "NameMenu"));
    T_ASSERT(mlc_disabled(row, "TeamButton"));
    T_ASSERT(!mlc_disabled(row, "RaceMenu"));
    T_ASSERT(!cancel->disabled);
    T_EQ(mlc_count(chat ? chat->Text : NULL, "Fixture starting in"), 0);
    T_EQ(mlc_ticks, 0);

    /* Each step is one line of the game's own text and one tick; a repeated packet adds neither. */
    for (uint32_t n = BZ_LOBBY_COUNTDOWN_FROM; n >= 1; n--) {
        char line[64];
        state.countdown = n;
        api.UpdateLobbySetup(&state);
        api.UpdateLobbySetup(&state);
        test_glue_tick(16);
        snprintf(line, sizeof(line), "Fixture starting in |R%u|Cffff0000 ...", (unsigned)n);
        T_EQ(mlc_count(chat->Text, line), 1);
        T_EQ(mlc_ticks, BZ_LOBBY_COUNTDOWN_FROM - n + 1);
        T_EQ(cancel->disabled, n <= BZ_LOBBY_COUNTDOWN_CANCEL_LOCK);
        T_EQ(mlc_disabled(row, "RaceMenu"), n <= BZ_LOBBY_COUNTDOWN_RACE_LOCK);
        if (n == BZ_LOBBY_COUNTDOWN_CANCEL_LOCK) { /* Escape is Cancel, and as locked */
            captured_command[0] = '\0';
            api.KeyEvent(27, 0, true, M_Time());
            test_glue_tick(667);
            test_glue_tick(1000);
            T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
            T_NULL(strstr(captured_command, "menu_multiplayer"));
        }
    }
    T_EQ(mlc_count(chat->Text, "Fixture starting in"), BZ_LOBBY_COUNTDOWN_FROM);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
