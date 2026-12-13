#ifdef BZ_TESTS
/*
 * t_menu_escape_back.c — Escape on a Game Menu page does what the page's own back button does, as 1.29.2 does (#966).
 * Measured 2026-12-13 at 800x600 (probe ht4, a single-player map): Escape on Help, Tips, Options, Save Game, Load
 * Game and End Game Options goes back to the main panel, and a second Escape closes the menu. Ours closed the whole
 * menu from every page. The game marks such a page's window UI_WINDOW_ESCAPE_BACK; the client then sends
 * UI_WINDOW_ESCAPE_COMMAND with the window's id instead of closing it, and the game runs the back button's command.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static EscMenuMainPanelGame_t mesc_menu;
static EscMenuSaveGamePanel_t mesc_save_menu;
static MapListBox_t mesc_list_art;
static FRAMEDEF mesc_list, mesc_placeholder;
static mapInfo_t const *mesc_info;
static __typeof__(gi.Write) mesc_old_write;
static __typeof__(gi.unicast) mesc_old_unicast;
static __typeof__(gi.VisitCatalog) mesc_old_catalog;
static uint32_t mesc_state, mesc_flags, mesc_windows;

/* The third long after svc_window's opcode is the window's flags (UI_WriteWindowStart). */
static void mesc_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : 0;
    if (type == PF_BYTE && !mesc_state && value == svc_window) mesc_state = 1;
    else if (mesc_state == 1 && type == PF_BYTE) mesc_state = 2;
    else if (mesc_state >= 2 && mesc_state < 5 && type == PF_LONG && ++mesc_state == 5)
        mesc_flags = (uint32_t)value, mesc_windows++, mesc_state = 0;
}
static void mesc_unicast(edict_t *ent) { (void)ent; }
static uint32_t mesc_no_saves(gameCatalogKind_t kind, cstring_t dir, gameCatalogVisit_t visit, void *context) {
    (void)dir;
    (void)kind; (void)visit; (void)context;
    return 0;
}

/* A single-player game with no save and the Game Menu's panels, their back buttons spawned, and a ready Save/Load
 * panel (its authored controls stand in as one placeholder, as t_menu_help_tips.c's do). */
static edict_t *mesc_begin(void) {
    edict_t *player = &g_edicts[0];
    frameDef_t **buttons[] = {
        &hud.menu.SaveGameButton, &hud.menu.LoadGameButton, &hud.menu.HelpButton, &hud.menu.TipsButton,
        &hud.menu.ReturnButton, &hud.menu.HelpOKButton, &hud.menu.TipsBackButton, &hud.menu.TipsNextButton,
        &hud.menu.TipsOKButton, &hud.menu.PreviousButton, &hud.menu.ConfirmQuitCancelButton,
        &hud.save_menu.LoadGameLoadButton, &hud.save_menu.LoadGameCancelButton, &hud.save_menu.SaveGameDeleteButton,
    };
    frameDef_t *backdrop;

    setup_test_world();
    mesc_menu = hud.menu, mesc_save_menu = hud.save_menu, mesc_list_art = hud.save_list_art, mesc_list = hud.save_list;
    mesc_info = level.mapinfo, level.mapinfo = NULL;
    mesc_old_write = gi.Write, mesc_old_unicast = gi.unicast, mesc_old_catalog = gi.VisitCatalog;
    gi.Write = mesc_write, gi.unicast = mesc_unicast, gi.VisitCatalog = mesc_no_saves;
    memset(&hud.menu, 0, sizeof(hud.menu)), memset(&hud.save_menu, 0, sizeof(hud.save_menu));
    memset(&mesc_placeholder, 0, sizeof(mesc_placeholder));
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = backdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    hud.menu.MainPanel = UI_Spawn(FT_FRAME, backdrop), hud.menu.EndGamePanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.ConfirmQuitPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.HelpPanel = UI_Spawn(FT_FRAME, backdrop), hud.menu.TipsPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.HelpTextArea = UI_Spawn(FT_TEXTAREA, hud.menu.HelpPanel);
    hud.menu.TipsTextArea = UI_Spawn(FT_TEXTAREA, hud.menu.TipsPanel);
    FOR_LOOP(i, sizeof(buttons) / sizeof(*buttons)) *buttons[i] = UI_Spawn(FT_GLUETEXTBUTTON, backdrop);
    UI_SetOnClick(hud.menu.PreviousButton, "menu"), UI_SetOnClick(hud.menu.ConfirmQuitCancelButton, "menu_endgame");
    hud.save_menu.EscMenuSaveGamePanel = hud.save_menu.EscMenuSaveLoadContainer = &mesc_placeholder;
    hud.save_list_art.MapListBox = hud.save_list_art.MapListBoxBackdrop = &mesc_placeholder;
    hud.save_list_art.MapListScrollBar = hud.save_menu.SaveOnly = hud.save_menu.LoadOnly = &mesc_placeholder;
    hud.save_menu.SaveGameFileEditBox = hud.save_menu.SaveGameSaveButton = &mesc_placeholder;
    hud.save_menu.SaveGameCancelButton = &mesc_placeholder;
    hud.save_menu.SaveGameFileEditBoxText = UI_Spawn(FT_TEXT, backdrop);
    UI_InitFrame(&hud.save_list, FT_LISTBOX);
    UI_SetParent(&hud.save_list, hud.save_list_art.MapListBox);
    player->client = &game.clients[0];
    player->client->connected = true;
    player->client->ps.number = 0;
    mesc_state = mesc_flags = mesc_windows = 0;
    return player;
}

static void mesc_end(void) {
    gi.Write = mesc_old_write, gi.unicast = mesc_old_unicast, gi.VisitCatalog = mesc_old_catalog;
    level.mapinfo = mesc_info;
    hud.menu = mesc_menu, hud.save_menu = mesc_save_menu, hud.save_list_art = mesc_list_art, hud.save_list = mesc_list;
}

static void mesc_command(edict_t *player, cstring_t command) {
    G_ClientCommand(player, 1, (cstring_t[]){ command });
}

/* The client's Escape on the open menu window: UI_WINDOW_ESCAPE_COMMAND <its id>. */
static void mesc_escape(edict_t *player) {
    char id[16];
    snprintf(id, sizeof(id), "%u", (unsigned)BZ_WC3_WINDOW_MENU);
    G_ClientCommand(player, 2, (cstring_t[]){ UI_WINDOW_ESCAPE_COMMAND, id });
}

TEST(wc3_menu_escape_back, escape_on_a_page_goes_back_where_its_button_goes) {
    edict_t *player = mesc_begin();
    cstring_t const pages[] = { "menu_help", "menu_tips", "menu_endgame", "menu_load_game" };

    mesc_command(player, "menu");
    T_ASSERT(mesc_windows == 1 && !(mesc_flags & UI_WINDOW_ESCAPE_BACK)); /* Escape on the main panel closes it */
    FOR_LOOP(i, sizeof(pages) / sizeof(*pages)) {
        mesc_command(player, pages[i]);
        T_ASSERT(mesc_flags & UI_WINDOW_ESCAPE_BACK);
        mesc_windows = 0;
        mesc_escape(player);
        T_EQ(mesc_windows, 1u);
        T_ASSERT(!hud.menu.MainPanel->hidden && hud.menu.HelpPanel->hidden && hud.menu.EndGamePanel->hidden);
        T_ASSERT(!(mesc_flags & UI_WINDOW_ESCAPE_BACK));
    }

    /* Confirm Quit's Cancel goes back to End Game Options, and so does Escape there. */
    mesc_command(player, "menu_confirm_exit");
    T_ASSERT(mesc_flags & UI_WINDOW_ESCAPE_BACK);
    mesc_escape(player);
    T_ASSERT(!hud.menu.EndGamePanel->hidden && hud.menu.ConfirmQuitPanel->hidden);

    /* The main panel has no back: Escape there writes nothing (the client closed the window itself). */
    mesc_command(player, "menu");
    mesc_windows = 0;
    mesc_escape(player);
    T_EQ(mesc_windows, 0u);
    mesc_end();
}

TEST(wc3_menu_escape_back, escape_for_another_window_writes_nothing) {
    edict_t *player = mesc_begin();
    char id[16];

    mesc_command(player, "menu_help");
    mesc_windows = 0;
    snprintf(id, sizeof(id), "%u", (unsigned)BZ_WC3_WINDOW_MENU + 1);
    G_ClientCommand(player, 2, (cstring_t[]){ UI_WINDOW_ESCAPE_COMMAND, id });
    G_ClientCommand(player, 1, (cstring_t[]){ UI_WINDOW_ESCAPE_COMMAND });
    T_EQ(mesc_windows, 0u);
    mesc_end();
}
#endif
