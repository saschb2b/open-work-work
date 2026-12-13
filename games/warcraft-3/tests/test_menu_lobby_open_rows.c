/* test_menu_lobby_open_rows.c — nobody picks for an Open or a Closed row, and a free map shows such a row as its name
 * popup alone, as 1.29.2's LAN lobby does (issue #930, measured 2026-12-13 with tools/oww.py retail --lan): on Booty
 * Bay an Open or Closed row has only its name popup, on the host's screen and on a guest's, Full Observers or not; on
 * WarChasers (Fixed Player Settings) it also shows the race, team, colour and handicap the map gives it, each a plain
 * box without an arrow. A computer keeps its popups. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static void mlo_server_command(cstring_t text) { (void)text; }

/* A slot's control, from its row. */
static frameDef_t *mlo_control(uint32_t slot, cstring_t control) {
    char row[32];
    frameDef_t *frame;

    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    frame = UI_FindChildFrame(UI_FindFrame(row), control);
    T_NOT_NULL(frame);
    return frame;
}

/* Whether a slot's control shows its arrow: a popup's PopupArrowFrame, the team and colour buttons' own. */
static bool mlo_arrow(uint32_t slot, cstring_t control) {
    frameDef_t *frame = mlo_control(slot, control);
    char arrow[64];
    frameDef_t const *art;

    if (!frame) return false;
    snprintf(arrow, sizeof(arrow), "%sArrow", control);
    art = UI_FindChildFrame(frame, frame->Popup.ArrowFrame[0] ? frame->Popup.ArrowFrame : arrow);
    return art && !art->hidden && !frame->hidden;
}

/* Whether a row shows its race, team, colour and handicap (`shown`) or none of them. */
static bool mlo_picks_shown(uint32_t slot, bool shown) {
    cstring_t const controls[] = { "RaceMenu", "TeamButton", "ColorButton", "HandicapMenu" };
    bool all = true;

    FOR_LOOP(i, 4) {
        frameDef_t const *frame = mlo_control(slot, controls[i]);
        all = all && frame && frame->hidden == !shown;
    }
    return all;
}

static bool mlo_no_pick_arrow(uint32_t slot) {
    return !mlo_arrow(slot, "RaceMenu") && !mlo_arrow(slot, "TeamButton") && !mlo_arrow(slot, "ColorButton") &&
           !mlo_arrow(slot, "HandicapMenu");
}

/* The host on slot 0 of `map`, slot 1 of type `type` (nobody in it unless a computer). */
static lobbyState_t mlo_state(cstring_t map, lobbySlotType_t type) {
    lobbyState_t state = { .active = true, .slot_count = 2, .teams = 2, .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .name = "Host" },
            { .visible = true, .occupied = type == LOBBY_SLOT_COMPUTER, .client = MAX_CLIENTS, .map_player = 1,
              .type = type, .race = kPlayerRaceOrc, .color = 1, .handicap = 100 },
        } };
    snprintf(state.map_path, sizeof(state.map_path), "%s", map);
    return state;
}

TEST(menu_lobby_open_rows, an_open_or_closed_row_shows_its_name_alone_on_a_free_map) {
    menuImport_t saved = mi;
    lobbySlotType_t const empty[] = { LOBBY_SLOT_OPEN, LOBBY_SLOT_CLOSED };
    lobbyState_t state;
    menuExport_t api;

    test_glue_setup();
    mi.ServerCommand = mlo_server_command;
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    FOR_LOOP(i, 2) {
        state = mlo_state("Maps\\SlotList-plain.w3m", empty[i]);
        api.UpdateLobbySetup(&state);
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
        T_ASSERT(mlo_arrow(1, "NameMenu")); /* open, close, a computer */
        T_ASSERT(mlo_picks_shown(1, false));
        T_ASSERT(mlo_picks_shown(0, true) && mlo_arrow(0, "RaceMenu") && mlo_arrow(0, "HandicapMenu"));
    }
    /* A computer's row: the host picks for it. */
    state = mlo_state("Maps\\SlotList-plain.w3m", LOBBY_SLOT_COMPUTER);
    api.UpdateLobbySetup(&state);
    T_ASSERT(mlo_picks_shown(1, true));
    T_ASSERT(mlo_arrow(1, "RaceMenu") && mlo_arrow(1, "TeamButton") && mlo_arrow(1, "HandicapMenu"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lobby_open_rows, under_fixed_settings_an_open_row_shows_the_maps_picks_without_arrows) {
    menuImport_t saved = mi;
    lobbyState_t state = mlo_state("Maps\\FixedSettings.w3m", LOBBY_SLOT_OPEN);
    menuExport_t api;

    test_glue_setup();
    mi.ServerCommand = mlo_server_command;
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(mlo_arrow(1, "NameMenu"));
    T_ASSERT(mlo_picks_shown(1, true));
    T_ASSERT(mlo_no_pick_arrow(1)); /* #930: the handicap had its arrow */
    T_ASSERT(mlo_arrow(0, "HandicapMenu")); /* the host's own handicap stays open */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
