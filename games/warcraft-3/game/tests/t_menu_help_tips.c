#ifdef BZ_TESTS
/*
 * t_menu_help_tips.c — the Game Menu's Help, Tips and Load Game as 1.29.2 has them (#929). Measured 2026-12-13 at
 * 800x600 (probes ht1 to ht3, a single-player map, no save in the Wine prefix): Help and Tips are enabled; Help shows
 * UI\HelpStrings.txt in its text area, OK back to the menu; Tips opens on Tip1, Next and Back step through
 * UI\TipStrings.txt's TipCount tips and wrap at either end, OK goes back and a reopened Tips shows the tip last seen;
 * Load Game is enabled with no save and opens an empty list whose Load is disabled. Ours greyed all three
 * (docs/games/warcraft-3/in-game-menu.md). The fixture texts are tests/resources-src/UI/HelpStrings.txt and
 * TipStrings.txt (three tips).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static EscMenuMainPanelGame_t mht_menu;
static EscMenuSaveGamePanel_t mht_save_menu;
static MapListBox_t mht_list_art;
static FRAMEDEF mht_list, mht_placeholder;
static mapInfo_t const *mht_info;
static __typeof__(gi.Write) mht_old_write;
static __typeof__(gi.unicast) mht_old_unicast;
static __typeof__(gi.VisitCatalog) mht_old_catalog;

static void mht_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void mht_unicast(edict_t *ent) { (void)ent; }
static uint32_t mht_no_saves(gameCatalogKind_t kind, cstring_t dir, gameCatalogVisit_t visit, void *context) {
    (void)dir;
    (void)kind; (void)visit; (void)context;
    return 0;
}

/* A single-player game with no save, the Game Menu's main, Help and Tips panels and a ready Save/Load panel (its
 * authored controls stand in as one placeholder, as t_mp_save.c's do). */
static edict_t *mht_begin(void) {
    edict_t *player = &g_edicts[0];
    frameDef_t **buttons[] = {
        &hud.menu.SaveGameButton, &hud.menu.LoadGameButton, &hud.menu.HelpButton, &hud.menu.TipsButton,
        &hud.menu.ReturnButton, &hud.menu.HelpOKButton, &hud.menu.TipsBackButton, &hud.menu.TipsNextButton,
        &hud.menu.TipsOKButton, &hud.save_menu.LoadGameLoadButton, &hud.save_menu.LoadGameCancelButton,
        &hud.save_menu.SaveGameDeleteButton,
    };
    frameDef_t *backdrop;

    setup_test_world();
    mht_menu = hud.menu, mht_save_menu = hud.save_menu, mht_list_art = hud.save_list_art, mht_list = hud.save_list;
    mht_info = level.mapinfo, level.mapinfo = NULL;
    mht_old_write = gi.Write, mht_old_unicast = gi.unicast, mht_old_catalog = gi.VisitCatalog;
    gi.Write = mht_write, gi.unicast = mht_unicast, gi.VisitCatalog = mht_no_saves;
    memset(&hud.menu, 0, sizeof(hud.menu)), memset(&hud.save_menu, 0, sizeof(hud.save_menu));
    memset(&mht_placeholder, 0, sizeof(mht_placeholder)), memset(hud.menu_tip, 0, sizeof(hud.menu_tip));
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = backdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    hud.menu.MainPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.HelpPanel = UI_Spawn(FT_FRAME, backdrop), hud.menu.TipsPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.HelpTextArea = UI_Spawn(FT_TEXTAREA, hud.menu.HelpPanel);
    hud.menu.TipsTextArea = UI_Spawn(FT_TEXTAREA, hud.menu.TipsPanel);
    FOR_LOOP(i, sizeof(buttons) / sizeof(*buttons)) *buttons[i] = UI_Spawn(FT_GLUETEXTBUTTON, backdrop);
    hud.save_menu.EscMenuSaveGamePanel = hud.save_menu.EscMenuSaveLoadContainer = &mht_placeholder;
    hud.save_list_art.MapListBox = hud.save_list_art.MapListBoxBackdrop = &mht_placeholder;
    hud.save_list_art.MapListScrollBar = hud.save_menu.SaveOnly = hud.save_menu.LoadOnly = &mht_placeholder;
    hud.save_menu.SaveGameFileEditBox = hud.save_menu.SaveGameSaveButton = &mht_placeholder;
    hud.save_menu.SaveGameCancelButton = &mht_placeholder;
    hud.save_menu.SaveGameFileEditBoxText = UI_Spawn(FT_TEXT, backdrop);
    UI_InitFrame(&hud.save_list, FT_LISTBOX);
    UI_SetParent(&hud.save_list, hud.save_list_art.MapListBox);
    player->client = &game.clients[0];
    player->client->connected = true;
    player->client->ps.number = 0;
    return player;
}

static void mht_end(void) {
    gi.Write = mht_old_write, gi.unicast = mht_old_unicast, gi.VisitCatalog = mht_old_catalog;
    level.mapinfo = mht_info;
    hud.menu = mht_menu, hud.save_menu = mht_save_menu, hud.save_list_art = mht_list_art, hud.save_list = mht_list;
    memset(hud.menu_tip, 0, sizeof(hud.menu_tip));
}

static void mht_command(edict_t *player, cstring_t command, cstring_t arg) {
    G_ClientCommand(player, arg ? 2 : 1, (cstring_t[]){ command, arg });
}

/* The button takes a click that runs `command`. */
static bool mht_runs(frameDef_t const *button, cstring_t command) {
    return !button->disabled && !strcmp(button->OnClick, command);
}

TEST(wc3_menu_help_tips, help_and_tips_are_enabled_and_help_shows_the_help_strings) {
    edict_t *player = mht_begin();
    mht_command(player, "menu", NULL);
    T_ASSERT(mht_runs(hud.menu.HelpButton, "menu_help"));
    T_ASSERT(mht_runs(hud.menu.TipsButton, "menu_tips"));
    mht_command(player, "menu_help", NULL);
    T_ASSERT(!hud.menu.HelpPanel->hidden);
    T_ASSERT(hud.menu.MainPanel->hidden && hud.menu.TipsPanel->hidden);
    T_NOT_NULL(hud.menu.HelpTextArea->Text);
    if (hud.menu.HelpTextArea->Text) {
        T_ASSERT(!strncmp(hud.menu.HelpTextArea->Text, "|Cffc5ff26FIXTURE HELP|r", 24));
        T_NOT_NULL(strstr(hud.menu.HelpTextArea->Text, "- The first help line."));
    }
    T_ASSERT(mht_runs(hud.menu.HelpOKButton, "menu"));
    mht_command(player, "menu", NULL);
    T_ASSERT(!hud.menu.MainPanel->hidden && hud.menu.HelpPanel->hidden);
    mht_end();
}

TEST(wc3_menu_help_tips, tips_open_on_the_first_tip_wrap_both_ways_and_keep_the_last_seen) {
    edict_t *player = mht_begin();
    mht_command(player, "menu_tips", NULL);
    T_ASSERT(!hud.menu.TipsPanel->hidden);
    T_ASSERT(hud.menu.MainPanel->hidden && hud.menu.HelpPanel->hidden);
    T_STREQ(hud.menu.TipsTextArea->Text, "First fixture tip.");
    T_ASSERT(mht_runs(hud.menu.TipsNextButton, "menu_tips 1"));
    T_ASSERT(mht_runs(hud.menu.TipsBackButton, "menu_tips -1"));
    T_ASSERT(mht_runs(hud.menu.TipsOKButton, "menu"));
    mht_command(player, "menu_tips", "1");
    T_STREQ(hud.menu.TipsTextArea->Text, "|Cfffed312SECOND|r fixture tip.");
    mht_command(player, "menu_tips", "-1");
    mht_command(player, "menu_tips", "-1");
    T_STREQ(hud.menu.TipsTextArea->Text, "Third fixture tip.");
    mht_command(player, "menu", NULL);
    mht_command(player, "menu_tips", NULL);
    T_STREQ(hud.menu.TipsTextArea->Text, "Third fixture tip.");
    mht_command(player, "menu_tips", "1");
    T_STREQ(hud.menu.TipsTextArea->Text, "First fixture tip.");
    mht_end();
}

TEST(wc3_menu_help_tips, load_game_opens_an_empty_list_when_there_is_no_save) {
    edict_t *player = mht_begin();
    mht_command(player, "menu", NULL);
    T_ASSERT(mht_runs(hud.menu.LoadGameButton, "menu_load_game"));
    mht_command(player, "menu_load_game", NULL);
    T_ASSERT(hud.menu.MainPanel->hidden);
    T_ASSERT(hud.save_menu.LoadGameLoadButton->disabled);
    T_ASSERT(mht_runs(hud.save_menu.LoadGameCancelButton, "menu"));
    mht_end();
}
#endif
