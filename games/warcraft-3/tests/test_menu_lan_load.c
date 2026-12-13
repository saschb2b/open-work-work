/* test_menu_lan_load.c — the LAN screen's Load Game (screens/lan_load.c, issue #554 part 3). Retail 1.29.2's Load
 * Game lists the multiplayer saves with the selected one's map; Load Game hosts a lobby on that map whose rows are the
 * saved players', every one fixed: the host in the saved player of its name, each other saved player's row Open, a
 * computer still a computer. The host publishes the rows with no picks and names the save (lobby_load), which
 * test_server_lobby_load.c takes from there. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"
#include "common/difficulty.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MLL_MAP "Maps\\SlotList-forces.w3m" // Defenders: two User slots; Spawns: two Computer slots
#define MLL_SAVE "Two Forces"

static cstring_t (*mll_cvar)(cstring_t name, cstring_t fallback);

/* Two saves, newest first; the second is of a map this computer does not have. */
static uint32_t mll_list(string_t out, uint32_t size) {
    static char const names[] = MLL_SAVE "\0Elsewhere\0";
    T_ASSERT(size >= sizeof(names));
    memcpy(out, names, sizeof(names));
    return 2;
}

/* The saved game: Bob and Alice (this host) under Defenders, an Insane computer under Spawns, Carol watching. */
static bool mll_read(cstring_t name, saveLobby_t *out) {
    *out = (saveLobby_t){ .map = MLL_MAP, .options = WC3_MAP_RANDOM_RACES, .count = 4, .slots = {
        { .visible = true, .map_player = 0, .type = LOBBY_SLOT_HUMAN, .race = kPlayerRaceOrc, .color = 3,
          .handicap = 90, .name = "Bob" },
        { .visible = true, .map_player = 1, .type = LOBBY_SLOT_HUMAN, .race = kPlayerRaceUndead, .color = 1,
          .handicap = 100, .name = "Alice" },
        { .visible = true, .map_player = 2, .type = LOBBY_SLOT_COMPUTER, .race = kPlayerRaceNightElf, .team = 1,
          .color = 2, .difficulty = WC3_AI_DIFFICULTY_INSANE, .handicap = 100, .name = "Computer (Insane)" },
        { .visible = true, .map_player = 5, .type = LOBBY_SLOT_HUMAN, .team = LOBBY_TEAM_OBSERVER, .color = 5,
          .handicap = 100, .name = "Carol" } } };
    if (!strcmp(name, "Elsewhere")) snprintf(out->map, sizeof(out->map), "Maps\\Download\\Not Here.w3x");
    return !strcmp(name, MLL_SAVE) || !strcmp(name, "Elsewhere");
}

static cstring_t mll_name_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "name") ? "Alice" : mll_cvar(name, fallback);
}

static frameDef_t *mll_frame(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("LocalMultiplayerLoad"), name); }

static bool mll_slot_disabled(uint32_t slot, cstring_t control) {
    char row[32];
    frameDef_t const *frame;
    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    frame = UI_FindChildFrame(UI_FindFrame(row), control);
    T_NOT_NULL(frame);
    return !frame || frame->disabled;
}

/* The row the host publishes for a slot, as GameSetup_AppendLobbySlot writes it. */
static void mll_slot_line(string_t out, uint32_t size, uint32_t slot, lobbySlot_t const *row, cstring_t name) {
    snprintf(out, size, "lobby_slot %u 1 %u %u %u %u %u %u %u \"%s\"\n", slot, row->map_player, row->type, row->race,
             row->team, row->color, row->difficulty, row->handicap, name);
}

TEST(menu_lan_load, load_game_hosts_the_saves_lobby_with_its_rows_fixed) {
    menuImport_t saved = mi;
    frameDef_t *ok, *list;
    saveLobby_t lobby;
    lobbySlot_t row;
    char line[256];

    test_glue_setup();
    mll_cvar = mi.Cvar_String;
    mi.Cvar_String = mll_name_cvar;
    mi.ListMultiplayerSaves = mll_list;
    mi.ReadMultiplayerSave = mll_read;
    Cmd_ExecuteString("menu_multiplayer");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_STREQ(UI_FindFrame("LoadButton") ? UI_FindFrame("LoadButton")->OnClick : "", "menu_lan_load");
    Cmd_ExecuteString("menu_lan_load");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanLoadScreen);
    list = mll_frame("MapListBox"), ok = mll_frame("OKButton");
    T_NOT_NULL(list);
    T_NOT_NULL(ok);
    if (!list || !ok) {
        mi = saved;
        return;
    }
    uiMapListState_t const *rows = list->MapListControl.State;
    T_ASSERT(rows && rows->count == 2 && rows->selected == 0);
    T_STREQ(rows->items[0].name, MLL_SAVE);
    T_STREQ(rows->items[1].name, "Elsewhere");
    T_STREQ(ok->OnClick, "menu_lan_load_ok");
    T_STREQ(list->MapListControl.ActivateCommand, "menu_lan_load_ok"); /* a double click loads too */
    T_STREQ(mll_frame("CancelButton")->OnClick, "menu_multiplayer");

    /* a save of a map that is not here: the pane says so, and Load Game cannot host it */
    Cmd_ExecuteString("menu_lan_load_select 1");
    T_ASSERT(rows->selected == 1 && ok->disabled);
    T_STREQ(UI_FindChildFrame(mll_frame("MapInfoPane"), "MapDescValue")->Text, "Fixture map not found");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_lan_load_ok");
    T_ASSERT(UI_GetCurrentScreen() == &lanLoadScreen);

    Cmd_ExecuteString("menu_lan_load_select 0");
    T_ASSERT(!ok->disabled);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_lan_load_ok");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_NOT_NULL(strstr(captured_command, "lobby_prepare \"Maps\\\\SlotList-forces.w3m\"\n")); /* quoted: \\ */
    snprintf(line, sizeof(line), "lobby_options 0x%x\n", (unsigned)WC3_MAP_RANDOM_RACES);
    T_NOT_NULL(strstr(captured_command, line)); /* the saved game's options */
    mll_read(MLL_SAVE, &lobby);
    row = lobby.slots[0], row.type = LOBBY_SLOT_OPEN, row.race = kPlayerRaceNone; /* Bob's row is open for him */
    mll_slot_line(line, sizeof(line), 0, &row, "Fixture Open");
    T_NOT_NULL(strstr(captured_command, line));
    row = lobby.slots[1], row.race = kPlayerRaceNone;
    mll_slot_line(line, sizeof(line), 1, &row, "Alice"); /* the host plays its own saved player */
    T_NOT_NULL(strstr(captured_command, line));
    row = lobby.slots[2], row.race = kPlayerRaceNone; /* the saved game's Random Races: every row Random */
    mll_slot_line(line, sizeof(line), 2, &row, "Fixture Computer (Insane)");
    T_NOT_NULL(strstr(captured_command, line));
    row = lobby.slots[3], row.type = LOBBY_SLOT_OPEN, row.race = kPlayerRaceNone;
    mll_slot_line(line, sizeof(line), 3, &row, "Fixture Open");
    T_NOT_NULL(strstr(captured_command, line));
    T_NOT_NULL(strstr(captured_command, " 0x0 0x0 0x0 0x0\n")); /* nobody may change a row */
    T_NOT_NULL(strstr(captured_command, "lobby_load \"" MLL_SAVE "\"\n"));
    T_ASSERT(mll_slot_disabled(0, "NameMenu") && mll_slot_disabled(2, "NameMenu")); /* the host cannot close a row */
    T_ASSERT(mll_slot_disabled(1, "RaceMenu") && mll_slot_disabled(1, "TeamButton"));
    T_ASSERT(mll_slot_disabled(1, "ColorButton") && mll_slot_disabled(1, "HandicapMenu"));

    /* leaving the lobby forgets the save: the next lobby is a new game */
    Cmd_ExecuteString("menu_ingame");
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_map \"" MLL_MAP "\"");
    T_NOT_NULL(strstr(captured_command, "lobby_prepare"));
    T_NULL(strstr(captured_command, "lobby_load"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
