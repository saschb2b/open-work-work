#ifdef BZ_TESTS
/*
 * t_script_text_literal.c — a script's dialog and leaderboard texts are shown as written, never looked up as string
 * keys.
 *
 * Hero Line Wars 9.3 adds the difficulty buttons "EASY", "NORMAL", "HARD" and "INSANE", which 1.29.2 draws in
 * capitals although GlobalStrings.fdf has those keys ("Easy", ...). A probe map with DialogSetMessage "NORMAL",
 * DialogAddButton "EASY" and CreateLeaderboardBJ "HARD" showed all three as written in retail. UI_SetText looked its
 * text up in the string list, so ours drew "Normal", "Easy" and "Hard".
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define STL_MAX_FRAMES 128 // frames; one dialog or leaderboard write with room to spare

/* Each written frame's text: a HUD frame's inline, a window frame's offset into the arena its write ends with. */
static char stl_texts[STL_MAX_FRAMES][64];
static uintptr_t stl_offsets[STL_MAX_FRAMES];
static char stl_arena[MAX_MSGLEN];
static uint32_t stl_count, stl_windows;

static void stl_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    pfWriteData_t const *blob = data;
    if (type == PF_DATA && stl_windows && blob->size <= sizeof(stl_arena)) memcpy(stl_arena, blob->data, blob->size);
    if ((type != PF_UIFRAME && type != PF_UIWINDOWFRAME) || stl_count + stl_windows >= STL_MAX_FRAMES) return;
    if (type == PF_UIWINDOWFRAME) stl_offsets[stl_windows++] = (uintptr_t)frame->text;
    else snprintf(stl_texts[stl_count++], sizeof(stl_texts[0]), "%s", frame->text ? frame->text : "");
}

static void stl_unicast(edict_t *ent) { (void)ent; }
static int stl_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }
static int stl_image(cstring_t path) { return path && *path ? 1 : 0; }

static bool stl_wrote(cstring_t text) {
    FOR_LOOP(i, stl_count) if (!strcmp(stl_texts[i], text)) return true;
    FOR_LOOP(i, stl_windows) if (stl_offsets[i] && !strcmp(stl_arena + stl_offsets[i], text)) return true;
    return false;
}

/* The stock keys the script's texts happen to match. */
static void stl_strings(void) {
    static char fdf[] = "StringList {\n EASY \"Easy\",\n NORMAL \"Normal\",\n HARD \"Hard\",\n}\n";
    T_ASSERT(UI_ParseFDF_Buffer("ScriptTextLiteral.fdf", fdf));
    T_STREQ(UI_GetString("EASY"), "Easy");
}

TEST(wc3_script_text_literal, a_dialogs_title_and_buttons_are_not_looked_up) {
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    int (*image)(cstring_t) = game_test_media.ImageIndex;
    stbIniCache_t old_theme = game.config.theme, theme = { 0 };
    jassDialog_t *dialog;

    setup_test_world();
    stl_strings();
    T_ASSERT(Stb_IniCacheLoadBuffer(&theme, "[Default]\nEscMenuBackground=Bg.blp\nEscMenuBorder=Border.blp\n"));
    game.config.theme = theme;
    game_test_media.FontIndex = stl_font, game_test_media.ImageIndex = stl_image;
    game.clients[0].ps.number = 0, game.clients[0].connected = true, g_edicts[0].client = game.clients;
    T_NOT_NULL(dialog = G_JassDialogCreate());
    if (!dialog) return;
    G_JassDialogSetMessage(dialog, "NORMAL");
    T_NOT_NULL(G_JassDialogAddButton(dialog, "EASY", NULL));
    stl_count = stl_windows = 0;
    gi.Write = stl_write, gi.unicast = stl_unicast;
    UI_JassDialogShow(g_edicts, dialog);
    gi.Write = write, gi.unicast = unicast;
    G_JassDialogDestroy(dialog);
    game_test_media.FontIndex = font, game_test_media.ImageIndex = image;
    game.config.theme = old_theme;
    Stb_IniCacheFree(&theme);
    T_ASSERT(stl_wrote("NORMAL"));
    T_ASSERT(stl_wrote("EASY"));
    T_ASSERT(!stl_wrote("Normal") && !stl_wrote("Easy"));
}

TEST(wc3_script_text_literal, a_leaderboards_title_is_not_looked_up) {
    LeaderBoard_t old_bind = hud.leaderboard;
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    leaderboard_t *board;

    setup_test_world();
    stl_strings();
    UI_LoadHudCorner();
    UI_LoadHudLeaderboards();
    T_NOT_NULL(hud.leaderboard.Leaderboard);
    T_NOT_NULL(board = G_AllocLeaderboard());
    if (!hud.leaderboard.Leaderboard || !board) return;
    board->displayed_clients = board->laid_out_clients = 1u;
    board->show_label = board->show_names = board->show_values = true;
    strlcpy(board->label, "HARD", sizeof(board->label));
    G_SetPlayerLeaderboard(0, board);
    stl_count = stl_windows = 0;
    gi.Write = stl_write, gi.unicast = stl_unicast;
    UI_WriteLeaderboard(&g_edicts[0]);
    gi.Write = write, gi.unicast = unicast;
    G_SetPlayerLeaderboard(0, NULL);
    G_FreeLeaderboard(board);
    hud.leaderboard = old_bind;
    T_ASSERT(stl_wrote("HARD"));
    T_ASSERT(!stl_wrote("Hard"));
}
#endif
