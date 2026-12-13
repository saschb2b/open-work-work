/* test_menu_lobby_arrows.c — a lobby popup the player cannot change is a plain box in 1.29.2, without its arrow
 * (issue #827): its own name, the other players' rows on a guest's screen and the Open rows it cannot fill (measured
 * from a guest, #646's retail picture), and every row of a saved game's lobby (measured, #828). What the player may
 * change keeps its arrow. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MLA_ALL (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP) // every pick bit

static cstring_t (*mla_cvar)(cstring_t name, cstring_t fallback);

static cstring_t mla_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mla_cvar(name, fallback);
}
static void mla_server_command(cstring_t text) { (void)text; }

/* Whether a slot's control shows its arrow: a popup's PopupArrowFrame, the team and colour buttons' own. */
static bool mla_arrow(uint32_t slot, cstring_t control) {
    char row[32], arrow[64];
    frameDef_t const *frame, *art;

    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    frame = UI_FindChildFrame(UI_FindFrame(row), control);
    T_NOT_NULL(frame);
    if (!frame) return false;
    snprintf(arrow, sizeof(arrow), "%sArrow", control);
    art = UI_FindChildFrame((frameDef_t *)frame, frame->Popup.ArrowFrame[0] ? frame->Popup.ArrowFrame : arrow);
    T_NOT_NULL(art);
    return art && !art->hidden;
}

static bool mla_row_plain(uint32_t slot) {
    return !mla_arrow(slot, "NameMenu") && !mla_arrow(slot, "RaceMenu") && !mla_arrow(slot, "TeamButton") &&
           !mla_arrow(slot, "ColorButton") && !mla_arrow(slot, "HandicapMenu");
}

static lobbyState_t mla_state(uint32_t local_slot, uint32_t picks) {
    return (lobbyState_t){ .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2, .teams = 2,
        .local_slot = local_slot,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .picks = picks, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .color = 1, .handicap = 100, .picks = picks, .name = "Guest" },
        } };
}

TEST(menu_lobby_arrows, a_guest_sees_arrows_only_on_what_it_may_change) {
    menuImport_t saved = mi;
    lobbyState_t state = mla_state(1, MLA_ALL);
    menuExport_t api;

    test_glue_setup();
    mla_cvar = mi.Cvar_String, mi.Cvar_String = mla_guest_cvar, mi.ServerCommand = mla_server_command;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(mla_row_plain(0)); /* the host's row */
    T_ASSERT(!mla_arrow(1, "NameMenu")); /* its own name */
    T_ASSERT(mla_arrow(1, "RaceMenu") && mla_arrow(1, "TeamButton"));
    T_ASSERT(mla_arrow(1, "ColorButton") && mla_arrow(1, "HandicapMenu"));
    Cmd_ExecuteString("menu_ingame"); /* leave the lobby before the imports go back */
    mi = saved;
}

TEST(menu_lobby_arrows, the_host_sees_a_guests_name_arrow_and_none_in_a_saved_games_lobby) {
    menuImport_t saved = mi;
    lobbyState_t state = mla_state(0, MLA_ALL);
    saveLobby_t lobby = { .map = "Maps\\Transport.w3m", .count = 2 };
    menuExport_t api;

    test_glue_setup();
    mi.ServerCommand = mla_server_command;
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(mla_arrow(1, "NameMenu")); /* open, close, kick */
    T_ASSERT(!mla_arrow(1, "RaceMenu") && !mla_arrow(1, "ColorButton") && !mla_arrow(1, "HandicapMenu"));
    T_ASSERT(!mla_arrow(0, "NameMenu") && mla_arrow(0, "RaceMenu") && mla_arrow(0, "HandicapMenu"));

    /* A saved game's lobby: nobody may change a row. */
    GameSetup_SetLoad("Two Players", &lobby);
    state = mla_state(0, 0);
    api.UpdateLobbySetup(&state);
    T_ASSERT(mla_row_plain(0) && mla_row_plain(1));
    GameSetup_SetLoad(NULL, NULL);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
