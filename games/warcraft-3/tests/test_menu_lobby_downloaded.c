/* test_menu_lobby_downloaded.c — a LAN guest's lobby shows the map once its download from the host is in place
 * (issue #1203). The owner's WarChasers lobby: after "Guest1 has the map" the host showed the preview, 4 / Medium /
 * Cityscape, both force headings and the fixed picks of the Open rows, while the guest kept an empty preview frame,
 * three question marks and no headings. The download keeps the lobby's path, so the next lobby setup names the same
 * map, and the screen only read a map whose path changed. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MLD_FORCES "Maps\\SlotList-fixedcpu.w3m" // WarChasers' shape: Heroes and Denizens under Fixed Player Settings
#define MLD_PICTURE "Maps\\Launch-generated.w3m" // a map whose preview shows (its war3mapMap.blp)

static cstring_t (*mld_cvar)(cstring_t name, cstring_t fallback);
static int (*mld_read)(cstring_t path, void **buffer);
static cstring_t mld_source; /* what the download turns out to be; NULL while it is still coming */
static PATHSTR mld_path; /* where the download puts the host's map: the lobby's path */

/* What the map info pane shows: the three values, the player badge and the preview. */
typedef struct {
    char players[64], size[64], tiles[64], badge[16], image[MAX_PATHLEN];
    bool hidden;
} mldPane_t;

static cstring_t mld_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mld_cvar(name, fallback);
}
static void mld_server_command(cstring_t text) { (void)text; }

/* The downloaded map is not there until mld_source is set, then reads as that fixture. */
static int mld_read_file(cstring_t path, void **buffer) {
    if (strcmp(path, mld_path)) return mld_read(path, buffer);
    return mld_source ? mld_read(mld_source, buffer) : (buffer ? *buffer = NULL : NULL, -1);
}

static frameDef_t *mld_pane(cstring_t child) {
    return UI_FindChildFrame(UI_FindChildFrame(UI_FindFrame("GameChatroom"), "MapInfoPaneContainer"), child);
}
static frameDef_t *mld_row(uint32_t slot, cstring_t child) {
    char row[32];
    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    return UI_FindChildFrame(UI_FindFrame(row), child);
}

static mldPane_t mld_capture(void) {
    mldPane_t out = { .hidden = mld_pane("MinimapImage")->hidden };
    cstring_t image = UI_TextureName(mld_pane("MinimapImage")->Texture.Image), tail = image ? strrchr(image, '\\') : NULL;
    snprintf(out.players, sizeof(out.players), "%s", mld_pane("SuggestedPlayersValue")->Text);
    snprintf(out.size, sizeof(out.size), "%s", mld_pane("MapSizeValue")->Text);
    snprintf(out.tiles, sizeof(out.tiles), "%s", mld_pane("MapTilesetValue")->Text);
    snprintf(out.badge, sizeof(out.badge), "%s", mld_pane("MaxPlayersValue")->Text);
    snprintf(out.image, sizeof(out.image), "%s", tail ? tail : ""); /* the picture inside either path */
    return out;
}

/* Whether force `force`'s heading shows `text`. */
static bool mld_heading(uint32_t force, cstring_t text) {
    char name[32];
    snprintf(name, sizeof(name), "CreateGameForce%u", (unsigned)force);
    frameDef_t const *f = UI_FindFrame(name);
    return f && !f->hidden && f->Text && !strcmp(f->Text, text);
}

/* The guest's lobby while the host's map is coming, then after the setup that follows "mapready", which names the same
 * path: the pane must read as it does for the same map already on disk (the host's view of it). */
static void mld_arrive(menuExport_t const *api, lobbyState_t *state, cstring_t source) {
    mldPane_t got, want;

    mld_source = NULL;
    snprintf(mld_path, sizeof(mld_path), "Maps\\Download\\%s", strrchr(source, '\\') + 1);
    snprintf(state->map_path, sizeof(state->map_path), "%s", mld_path);
    api->UpdateLobbySetup(state);
    test_glue_tick(0);
    T_STREQ(mld_pane("SuggestedPlayersValue")->Text, UI_GetString("UNKNOWNMAP_SUGGESTEDPLAYERS"));
    T_STREQ(mld_pane("MapSizeValue")->Text, UI_GetString("UNKNOWNMAP_MAPSIZE"));
    T_ASSERT(mld_pane("MinimapImage")->hidden);
    T_ASSERT(!mld_heading(0, "Heroes"));
    mld_source = source;
    api->UpdateLobbySetup(state);
    test_glue_tick(0);
    got = mld_capture();
    snprintf(state->map_path, sizeof(state->map_path), "%s", source);
    api->UpdateLobbySetup(state);
    test_glue_tick(0);
    want = mld_capture();
    T_ASSERT(strcmp(got.players, UI_GetString("UNKNOWNMAP_SUGGESTEDPLAYERS")));
    T_STREQ(got.players, want.players);
    T_STREQ(got.size, want.size);
    T_STREQ(got.tiles, want.tiles);
    T_STREQ(got.badge, want.badge);
    T_EQ(got.hidden, want.hidden);
    T_STREQ(got.image, want.image);
    snprintf(state->map_path, sizeof(state->map_path), "%s", mld_path);
    api->UpdateLobbySetup(state); /* back on the downloaded copy for the row checks */
}

TEST(menu_lobby_downloaded, the_guest_reads_the_map_when_its_download_is_in_place) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .slot_count = 4, .teams = 2, .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .client = 1, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .picks = LOBBY_PICK_RACE, .name = "Guest1" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN,
              .race = kPlayerRaceOrc, .color = 1, .handicap = 100, .name = "Open" },
            { .visible = true, .occupied = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_COMPUTER,
              .race = kPlayerRaceNightElf, .team = 1, .color = 2, .handicap = 100, .name = "Computer (Normal)" },
            { .visible = true, .occupied = true, .client = MAX_CLIENTS, .map_player = 3, .type = LOBBY_SLOT_COMPUTER,
              .race = kPlayerRaceUndead, .team = 1, .color = 3, .handicap = 100, .name = "Computer (Normal)" },
        } };
    menuExport_t api;

    test_glue_setup();
    mld_cvar = mi.Cvar_String, mi.Cvar_String = mld_guest_cvar;
    mld_read = mi.FS_ReadFile, mi.FS_ReadFile = mld_read_file;
    mi.ServerCommand = mld_server_command;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    api = M_GetAPI(mi);
    snprintf(state.map_path, sizeof(state.map_path), "%s", MLD_FORCES);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    mld_arrive(&api, &state, MLD_FORCES);
    T_ASSERT(mld_heading(0, "Heroes") && mld_heading(1, "Denizens"));
    T_ASSERT(!mld_row(1, "RaceMenu")->hidden); /* the Open row's fixed Orc, as the host shows it */
    T_ASSERT(mld_row(0, "RaceMenu") && !mld_row(0, "RaceMenu")->disabled); /* the guest's own race stays its pick */
    mld_arrive(&api, &state, MLD_PICTURE);
    T_ASSERT(!mld_pane("MinimapImage")->hidden);
    /* The copy has its picture. Not its texture name: a whole suite run fills the menu's texture table first. */
    PATHSTR picture;
    T_ASSERT(UI_FindMapPreviewTexture(mld_path, picture, sizeof(picture)) && strstr(picture, "Download"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
