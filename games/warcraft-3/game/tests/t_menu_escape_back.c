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
#include "../hud/hud_menu_options.h"
#include "../hud/hud_window_state.h"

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
static char mesc_f10[64]; /* what F10 runs in the window written last (UI_SetWindowKey) */
static uint32_t mesc_f10_at; /* its place in the window's text, which follows the frames */

/* The third long after svc_window's opcode is the window's flags (UI_WriteWindowStart). */
static void mesc_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : 0;
    uiFrame_t const *frame = type == PF_UIWINDOWFRAME ? data : NULL;
    if (frame && frame->hotkey == HUD_KEY_F10) mesc_f10_at = (uint32_t)(uintptr_t)frame->onclick;
    if (type == PF_DATA && mesc_f10_at) {
        snprintf(mesc_f10, sizeof(mesc_f10), "%s", (cstring_t)((pfWriteData_t const *)data)->data + mesc_f10_at);
        mesc_f10_at = 0;
    }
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

/* F10 in the open menu does what Escape does there (#2957, tools/parity/probes/input-menu-keys.txt): it closes the main
 * panel and goes one page back everywhere else. Ours left the menu as it was. */
TEST(wc3_menu_escape_back, f10_closes_the_menu_and_goes_back_on_a_page) {
    edict_t *player = mesc_begin();
    struct { cstring_t command, f10; } const pages[] = {
        { "menu", UI_WINDOW_CLOSE_NOTIFY_ACTION }, { "menu_help", "menu" }, { "menu_tips", "menu" },
        { "menu_endgame", "menu" }, { "menu_load_game", "menu" }, { "menu_confirm_exit", "menu_endgame" },
        { "menu", UI_WINDOW_CLOSE_NOTIFY_ACTION },
    };

    FOR_LOOP(i, sizeof(pages) / sizeof(*pages)) {
        mesc_f10[0] = '\0';
        mesc_command(player, pages[i].command);
        T_STREQ(mesc_f10, pages[i].f10);
    }
    /* A player who lost has no way back to the game, by this key either. */
    player->client->jass.removed = true;
    mesc_f10[0] = '\0';
    mesc_command(player, "menu");
    T_STREQ(mesc_f10, "");
    player->client->jass.removed = false;
    mesc_end();
}

/* OK, Cancel, Escape and F10 on Gameplay, Video and Sound go back to the Options list in 1.29.2 (input-menu-options.txt),
 * which a second step leaves for the main panel; ours left every page for the main panel. The client keeps or restores
 * the page's settings as its button ends the edit, so each page's button begins one: Options did, for the first page. */
TEST(wc3_menu_escape_back, an_options_page_goes_back_to_the_options_list) {
    EscMenuOptionsPanel_t const old_options = hud.options;
    EscMenuOptionsPanel_t *o = &hud.options;
    edict_t *player = mesc_begin();
    frameDef_t **frames[] = {
        &o->EscMenuOptionsPanel, &o->OptionsPanel, &o->BottomButtonPanel, &o->GameplayPanel, &o->VideoPanel, &o->SoundPanel,
        &o->NetworkPanel, &o->GameplayButton, &o->VideoButton, &o->SoundButton, &o->NetworkButton,
        &o->OptionsPreviousButton, &o->OptionsOKButton, &o->OptionsCancelButton,
    };

    memset(o, 0, sizeof(*o));
    FOR_LOOP(i, sizeof(frames) / sizeof(*frames)) *frames[i] = UI_Spawn(FT_FRAME, hud.menu.EscMenuBackdrop);
    UI_WireGameMenuOptions(o);
    frameDef_t const *const pages[] = { o->GameplayButton, o->VideoButton, o->SoundButton };
    size_t const begin = strlen(UI_WINDOW_CVAR_TX_BEGIN_COMMAND_PREFIX);
    FOR_LOOP(i, sizeof(pages) / sizeof(*pages)) {
        T_ASSERT(!strncmp(pages[i]->OnClick, UI_WINDOW_CVAR_TX_BEGIN_COMMAND_PREFIX, begin));
        mesc_command(player, pages[i]->OnClick + begin);
        T_ASSERT(o->OptionsPanel->hidden && !o->BottomButtonPanel->hidden && (mesc_flags & UI_WINDOW_ESCAPE_BACK));
        T_STREQ(o->OptionsOKButton->OnClick, UI_WINDOW_CVAR_TX_ACCEPT_COMMAND_PREFIX "wc3_menu_options");
        T_STREQ(mesc_f10, UI_WINDOW_CVAR_TX_CANCEL_COMMAND_PREFIX "wc3_menu_options");
        mesc_escape(player);
        T_ASSERT(!o->OptionsPanel->hidden && o->BottomButtonPanel->hidden && hud.menu.MainPanel->hidden);
        T_STREQ(mesc_f10, "menu");
        mesc_escape(player);
        T_ASSERT(!hud.menu.MainPanel->hidden);
        T_STREQ(mesc_f10, UI_WINDOW_CLOSE_NOTIFY_ACTION);
    }
    hud.options = old_options;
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
