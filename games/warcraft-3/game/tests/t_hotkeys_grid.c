#ifdef BZ_TESTS
/* The Options' Hotkeys page's Grid layout (games/warcraft-3/common/hotkeys.c, docs/games/warcraft-3/hotkey-editor.md)
 * on the game's own cards: the text the page writes from the profile files, sent as a client sends its
 * CustomKeys.txt (g_custom_keys.c), gives each button the letter of its cell, and the game's reader keeps every line
 * of it. The fixture's Peasant has Gather at 0,1 (G) and Repair at 1,1 (R): A and S on the grid. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "games/warcraft-3/common/hotkeys.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);

#define HKG_PEASANT MAKEFOURCC('h','p','e','a')

/* The key lines of a CustomKeys.txt text: neither its comment nor its [section] headers. */
static uint32_t hkg_key_lines(cstring_t text) {
    uint32_t n = 0;
    for (cstring_t line = text; line && *line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : line + strlen(line))
        n += line[0] != '[' && line[0] != '/' && line[0] != '\n';
    return n;
}

TEST(wc3_hotkeys_grid, grid_moves_every_key_to_its_cells_letter) {
    gameClient_t *const ui_client = ui_current_client;
    stbIniCache_t data = { 0 };
    edict_t *peasant = NULL;
    gameCommandButton_t gather = { 0 }, repair = { 0 };
    char *grid;
    reset_entities(); setup_test_world();
    G_ResetCustomKeys();
    T_ASSERT(Stb_IniCacheLoadFiles(&data, hotkeys_files));
    T_NOT_NULL(grid = Hotkeys_Grid(&data));
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call CreateUnit(Player(0), 'hpea', 300.0, 0.0, 270.0)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == HKG_PEASANT) peasant = ent;
    T_NOT_NULL(peasant);
    g_edicts[0].client = &game.clients[0], game.clients[0].ps.number = 0;
    ui_current_client = &game.clients[0];
    T_EQ(G_SetCustomKeys(0, grid), hkg_key_lines(grid)); /* the game's reader drops no line of it */
    T_ASSERT(peasant && G_BuildCommandButton(peasant, "Ahar", false, 0, &gather));
    T_ASSERT(peasant && G_BuildCommandButton(peasant, "Arep", false, 0, &repair));
    T_EQ(gather.x, 0); T_EQ(gather.y, 1); T_EQ(gather.hotkey, 'A');
    T_EQ(repair.x, 1); T_EQ(repair.y, 1); T_EQ(repair.hotkey, 'S');
    free(grid);
    Stb_IniCacheFree(&data);
    ui_current_client = ui_client;
    G_ResetCustomKeys();
    g_edicts[0].client = NULL;
    reset_entities(); setup_test_world();
}
#endif
