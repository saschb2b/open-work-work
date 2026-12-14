#ifdef BZ_TESTS
/*
 * t_cursor_release.c: the windows the game marks UI_WINDOW_FREE_CURSOR, the ones during which the client lets the
 * pointer leave the game window. Retail 1.29.2 frees its cursor for its game menu (F10) and when the local player's
 * game ends, and keeps it for script dialogs (docs/architecture/cursor-confinement.md); the client's side of the
 * contract is tested in client/cl_cursor.c.
 */
#include "shared/test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);

#define CURSOR_MAX_OPENS 8 // windows; more than one test opens

/* Each svc_window UI_WINDOW_OPEN header the game writes: byte svc_window, byte op, long id, long class, long flags. */
static struct { uint32_t id, flags; } cursor_opens[CURSOR_MAX_OPENS];
static uint32_t cursor_num_opens, cursor_write_state;
static void cursor_test_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : -1;
    if (cursor_write_state == 0) cursor_write_state = type == PF_BYTE && value == svc_window;
    else if (cursor_write_state == 1) cursor_write_state = type == PF_BYTE && value == UI_WINDOW_OPEN ? 2 : 0;
    else if (cursor_write_state == 2 && cursor_num_opens < CURSOR_MAX_OPENS)
        cursor_opens[cursor_num_opens].id = (uint32_t)value, cursor_write_state = 3;
    else if (cursor_write_state == 3) cursor_write_state = 4;
    else if (cursor_write_state == 4) cursor_opens[cursor_num_opens++].flags = (uint32_t)value, cursor_write_state = 0;
    else cursor_write_state = 0;
}
static void cursor_test_unicast(edict_t *ent) { (void)ent; }
static int cursor_test_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }
static int cursor_test_image(cstring_t path) { return path && *path ? 1 : 0; }

/* The flags of the last window the game opened with `id`; 0 when it opened none. */
static uint32_t cursor_window_flags(uint32_t id) {
    for (uint32_t i = cursor_num_opens; i-- > 0;)
        if (cursor_opens[i].id == id) return cursor_opens[i].flags;
    return 0;
}

TEST(wc3_cursor_release, game_menu_and_result_dialog_free_the_pointer_script_dialogs_keep_it) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    edict_t *player = &g_edicts[0];
    frameDef_t *backdrop;
    jassDialog_t *dialog;

    setup_test_world();
    UI_ResetHud();
    UI_ClearTemplates();
    player->client = &game.clients[0];
    player->client->connected = true;
    player->client->ps.number = 0;
    cursor_num_opens = cursor_write_state = 0;
    gi.Write = cursor_test_write;
    gi.unicast = cursor_test_unicast;
    game_test_media.FontIndex = cursor_test_font;
    game_test_media.ImageIndex = cursor_test_image;

    /* F10: the player's "menu" command opens the game menu window. */
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = backdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    hud.menu.MainPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.ReturnButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.MainPanel);
    G_ClientCommand(player, 1, (cstring_t[]){ "menu" });
    T_ASSERT(cursor_window_flags(BZ_WC3_WINDOW_MENU) & UI_WINDOW_FREE_CURSOR);

    /* The end of the local player's game: the victory or defeat dialog. */
    hud.result.GameResultDialog = UI_Spawn(FT_FRAME, NULL);
    UI_ShowGameResult(player, 1);
    T_ASSERT(cursor_window_flags(BZ_WC3_WINDOW_RESULT) & UI_WINDOW_FREE_CURSOR);

    /* DialogDisplay: modal, but the pointer stays in the game window. */
    dialog = G_JassDialogCreate();
    T_NOT_NULL(dialog);
    snprintf(dialog->message, sizeof(dialog->message), "Choose a route");
    T_NOT_NULL(G_JassDialogAddButton(dialog, "Continue", NULL));
    UI_JassDialogShow(player, dialog);
    T_ASSERT(cursor_window_flags(WC3_JASS_DIALOG_WINDOW) & UI_WINDOW_MODAL);
    T_ASSERT(!(cursor_window_flags(WC3_JASS_DIALOG_WINDOW) & UI_WINDOW_FREE_CURSOR));

    G_JassDialogDestroy(dialog);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.FontIndex = old_font;
    game_test_media.ImageIndex = old_image;
    UI_ClearTemplates();
    UI_ResetHud();
}
#endif
