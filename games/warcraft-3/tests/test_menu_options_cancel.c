/* test_menu_options_cancel.c — how a visit to the main menu's Options ends (docs/design/behaviors/changes-and-undo.md): a
 * change applies at once, OK keeps it, and Cancel and Escape put back every setting of every page, as measured in 1.29.2.
 * Cancel used to keep the changes and Escape did nothing. The cvars and the command buffer are the game's own. */
#include <string.h>

#include "test.h"
#include "common/common.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../menu/screens/options_local.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MOC_RETURN 13 // the Return key, as SDL numbers it
#define MOC_ESCAPE 27 // the Escape key

/* The two rows only the main menu has, Game Port and Display, and what they hold before the visit. */
static struct { cstring_t cvar, value; } const moc_rows[] = {
    { "game_port", "6112" },
    { "vid_mode", "2" },
    { "vid_native", "0" },
    { "vid_fullscreen", "0" },
};
#define MOC_SETTINGS (OPTC_COUNT + sizeof(moc_rows) / sizeof(*moc_rows)) // every setting the screen can change

static PATHSTR moc_outside[MOC_SETTINGS]; /* the values the other tests left, put back at the end */
static PATHSTR moc_before[MOC_SETTINGS];  /* the values the visit starts with */
static uint32_t moc_applied;              /* times OK had the client open the window anew and write config.cfg */

static cstring_t moc_cvar(uint32_t i) { return i < OPTC_COUNT ? options_controls[i].cvar : moc_rows[i - OPTC_COUNT].cvar; }
static void moc_set(cstring_t name, cstring_t value) { Cvar_Set(name, value); }
static void moc_copy(PATHSTR *to) { FOR_LOOP(i, MOC_SETTINGS) snprintf(to[i], sizeof(to[i]), "%s", Cvar_String(moc_cvar(i), "")); }

/* The menu's commands run as in the game but for OK's last ones, which would write the config.cfg of whoever tests. */
static void moc_execute(cstring_t text) {
    if (strstr(text, "writeconfig")) moc_applied++;
    else Cbuf_AddText(text);
}

/* True when every setting holds the value in `want`; names those that do not. */
static bool moc_holds(PATHSTR const *want) {
    uint32_t wrong = 0;
    FOR_LOOP(i, MOC_SETTINGS) {
        if (!strcmp(Cvar_String(moc_cvar(i), ""), want[i])) continue;
        fprintf(stderr, "menu_options_cancel: %s is \"%s\", not \"%s\"\n", moc_cvar(i), Cvar_String(moc_cvar(i), ""), want[i]);
        wrong++;
    }
    return !wrong;
}

/* The frame's commands run and the panels change over: out, swap, in, landed. */
static void moc_settle(void) {
    Cbuf_Execute();
    test_glue_tick(667), test_glue_tick(1), test_glue_tick(1000), test_glue_tick(1000);
}

/* The Options screen as the main menu opens it, over what a new player has. */
static void moc_open(void) {
    Cbuf_AddText("menu_options\n");
    moc_settle();
    T_ASSERT(UI_GetCurrentScreen() == &optionsMenuScreen);
}

static void moc_start(void) {
    test_glue_setup();
    mi.Cvar_String = Cvar_String, mi.Cvar_Set = moc_set, mi.Cmd_ExecuteText = moc_execute;
    moc_applied = 0;
    moc_copy(moc_outside);
    FOR_LOOP(i, OPTC_COUNT) Cvar_SetValue(options_controls[i].cvar, options_controls[i].fallback);
    Cvar_Set(options_controls[OPTC_OUTPUT_DEVICE].cvar, "Speakers");
    Cvar_Set(options_controls[OPTC_MUTED_PLAYERS].cvar, "Foe\\Zoe");
    FOR_LOOP(i, sizeof(moc_rows) / sizeof(*moc_rows)) Cvar_Set(moc_rows[i].cvar, moc_rows[i].value);
    moc_copy(moc_before);
}

static void moc_end(menuImport_t const *saved) {
    Cmd_ExecuteString("menu_ingame");
    FOR_LOOP(i, MOC_SETTINGS) Cvar_Set(moc_cvar(i), moc_outside[i]);
    mi = *saved;
}

/* A page of the screen, opened by the command of its button, and a setting's control on it. */
static frameDef_t *moc_page(optionsPageId_t id) {
    char command[64];
    snprintf(command, sizeof(command), "menu_options_%s\n", options_pages[id].command);
    Cbuf_AddText(command);
    moc_settle();
    return OptionsPage_Find(UI_FindFrame("OptionsControlLayer"), options_pages[id].name, "Panel");
}
static frameDef_t *moc_control(frameDef_t *panel, optionsControlId_t id) { return OptionsPage_Control(panel, &options_controls[id]); }

static void moc_tick(frameDef_t *box) {
    T_NOT_NULL(box);
    if (box) box->ui_flags ^= UIFLAG_CHECKED;
    optionsMenuScreen.refresh(0);
}

/* The player opens a list and picks the row with this value. */
static void moc_pick(frameDef_t *popup, int32_t value) {
    frameDef_t *menu = popup ? UI_PopupMenuFrame(popup) : NULL;
    rect_t rect = { 0 };
    uint32_t row = 0;
    T_NOT_NULL(menu);
    if (!menu) return;
    UI_TogglePopup(popup);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    T_ASSERT(UI_FrameLaidOutRect(menu, &rect));
    FOR_LOOP(i, menu->Menu.ItemCount) if (menu->Menu.Items[i].value == value) row = i;
    UI_PopupSelectItem(rect.x + rect.w / 2, rect.y + (menu->Menu.Border > 0 ? menu->Menu.Border : 0.006f) +
                                                (menu->Menu.Item.Height > 0 ? menu->Menu.Item.Height : 0.014f) * (row + 0.5f));
    Cbuf_Execute();
}

/* One change of each kind on five pages, Game Port typed and entered last: each applies at once. */
static void moc_change(void) {
    frameDef_t *panel = moc_page(OPTP_INTERFACE), *slider, *port = UI_FindFrame("GamePortEditBox");
    moc_tick(moc_control(panel, OPTC_GAME_TIMER));
    moc_pick(moc_control(moc_page(OPTP_MULTIPLAYER), OPTC_MUTED_PLAYERS), 1);
    panel = moc_page(OPTP_VIDEO);
    moc_pick(moc_control(panel, OPTC_FPS_LIMIT), 120);
    moc_pick(UI_FindFrame("ResolutionMenu"), 1);
    panel = moc_page(OPTP_SOUND);
    moc_pick(moc_control(panel, OPTC_OUTPUT_DEVICE), 2);
    if ((slider = moc_control(panel, OPTC_MUSIC_VOLUME))) slider->Slider.InitialValue = slider->Slider.MaxValue * 0.4f;
    optionsMenuScreen.refresh(0);
    moc_page(OPTP_GAMEPLAY);
    UI_SetEditValue(port, "27911"), UI_EditboxFocusOnHit(port);
    M_GetAPI(mi).KeyEvent(MOC_RETURN, 0, true, M_Time());
    Cbuf_Execute();
    T_STREQ(Cvar_String("cl_game_timer", ""), "0");
    T_STREQ(Cvar_String("cl_muted_players", ""), "Zoe");
    T_STREQ(Cvar_String("com_maxfps", ""), "120");
    T_STREQ(Cvar_String("vid_mode", ""), "1");
    T_STREQ(Cvar_String("s_device", ""), "Headset");
    T_STREQ(Cvar_String("s_musicvolume", ""), "0.40");
    T_STREQ(Cvar_String("game_port", ""), "27911");
}

/* How the player leaves: a click on one of the screen's buttons, or NULL for Escape. */
static void moc_leave(cstring_t button) {
    if (button) UI_QueueCommand(UI_FindFrame(button)->OnClick);
    else M_GetAPI(mi).KeyEvent(MOC_ESCAPE, 0, true, M_Time());
    moc_settle();
}

/* Whatever page the player is on when leaving, the changes of all of them go back, and nothing is applied or written. */
TEST(menu_options_cancel, cancel_and_escape_put_every_page_back) {
    static cstring_t const ways[] = { "CancelButton", NULL };
    menuImport_t saved = mi;
    moc_start();
    FOR_LOOP(i, sizeof(ways) / sizeof(*ways)) {
        moc_open();
        moc_change();
        moc_leave(ways[i]);
        T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
        T_ASSERT(moc_holds(moc_before));
        T_EQ(moc_applied, 0);
        moc_open(); /* the controls show what was put back */
        T_ASSERT(moc_control(moc_page(OPTP_INTERFACE), OPTC_GAME_TIMER)->ui_flags & UIFLAG_CHECKED);
        T_STREQ(UI_EditValue(UI_FindFrame("GamePortEditBox")), "6112");
        moc_leave(ways[i]);
    }
    moc_end(&saved);
}

/* OK keeps the changes, and the next visit's Cancel goes back to them, not to what was there before. */
TEST(menu_options_cancel, ok_keeps_the_changes_of_the_visit) {
    menuImport_t saved = mi;
    PATHSTR kept[MOC_SETTINGS];
    moc_start();
    moc_open();
    moc_change();
    moc_copy(kept);
    moc_leave("OKButton");
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    T_ASSERT(moc_holds(kept));
    T_EQ(moc_applied, 1);
    moc_open();
    moc_tick(moc_control(moc_page(OPTP_INTERFACE), OPTC_MINE_WORKERS));
    T_STREQ(Cvar_String("cl_mine_workers", ""), "0");
    moc_leave("CancelButton");
    T_ASSERT(moc_holds(kept));
    moc_end(&saved);
}

/* Muted Players says how many names are muted and lists them (#2970). A pick lets that one go and the list shows the
 * others, until it is empty, whose one row does nothing. */
TEST(menu_options_cancel, muted_players_are_listed_and_let_go) {
    menuImport_t saved = mi;
    frameDef_t *popup, *menu, *title;
    moc_start();
    moc_open();
    popup = moc_control(moc_page(OPTP_MULTIPLAYER), OPTC_MUTED_PLAYERS);
    menu = popup ? UI_PopupMenuFrame(popup) : NULL, title = popup ? UI_PopupTitleTextFrame(popup) : NULL;
    T_NOT_NULL(menu);
    T_NOT_NULL(title);
    if (menu && title) {
        T_STREQ(title->Text, "2 players");
        T_EQ(menu->Menu.ItemCount, 2);
        T_STREQ(menu->Menu.Items[0].text, "Unmute Foe");
        moc_pick(popup, 2), optionsMenuScreen.refresh(0);
        T_STREQ(Cvar_String("cl_muted_players", ""), "Foe");
        T_STREQ(title->Text, "1 player");
        T_EQ(menu->Menu.ItemCount, 1);
        moc_pick(popup, 1), optionsMenuScreen.refresh(0);
        T_STREQ(Cvar_String("cl_muted_players", "-"), "");
        T_STREQ(title->Text, UI_GetString("NONE"));
        moc_pick(popup, 0), optionsMenuScreen.refresh(0);
        T_STREQ(title->Text, UI_GetString("NONE"));
        Cbuf_AddText("menu_unmute 3\n"), Cbuf_Execute();
        T_STREQ(Cvar_String("cl_muted_players", "-"), "");
    }
    moc_leave("CancelButton");
    T_ASSERT(moc_holds(moc_before));
    moc_end(&saved);
}

/* Cancel belongs to the visit: the command typed when Options is not up has nothing to put back. */
TEST(menu_options_cancel, the_command_alone_leaves_the_settings_alone) {
    menuImport_t saved = mi;
    moc_start();
    moc_open();
    moc_leave("CancelButton");
    Cvar_Set("cl_mine_workers", "0");
    Cbuf_AddText("menu_options_cancel\n");
    moc_settle();
    T_STREQ(Cvar_String("cl_mine_workers", ""), "0");
    moc_end(&saved);
}

/* Escape with a list open closes the list, and the next one leaves; typing in Game Port it leaves at once and what was
 * typed is gone, both as in 1.29.2. */
TEST(menu_options_cancel, escape_closes_a_list_first_and_leaves_the_port_box) {
    menuImport_t saved = mi;
    frameDef_t *port;
    moc_start();
    moc_open();
    UI_TogglePopup(moc_control(moc_page(OPTP_VIDEO), OPTC_FPS_LIMIT));
    T_ASSERT(UI_HasActivePopup());
    moc_leave(NULL);
    T_ASSERT(!UI_HasActivePopup() && UI_GetCurrentScreen() == &optionsMenuScreen);
    moc_leave(NULL);
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    moc_open();
    port = UI_FindFrame("GamePortEditBox");
    UI_SetEditValue(port, "27911"), UI_EditboxFocusOnHit(port);
    moc_leave(NULL);
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    T_ASSERT(moc_holds(moc_before));
    moc_end(&saved);
}

static frameDef_t *moc_reforged(void) {
    frameDef_t *button = OptionsPage_Find(moc_page(OPTP_QUALITY), options_reforged.name, "Button");
    T_NOT_NULL(button);
    if (button) UI_QueueCommand(button->OnClick);
    moc_settle();
    return OptionsPage_Find(UI_FindFrame("OptionsControlLayer"), options_reforged.name, "Panel");
}

/* Reforged Graphics is a step of Image Quality's visit: its OK and Cancel lead back there, its Cancel takes back what was
 * changed on it alone, and the screen's own Cancel takes back both. */
TEST(menu_options_cancel, reforged_graphics_leads_back_to_image_quality) {
    menuImport_t saved = mi;
    frameDef_t *quality, *panel;
    moc_start();
    moc_open();
    moc_tick(moc_control(moc_page(OPTP_QUALITY), OPTC_REFORGED));
    panel = moc_reforged();
    T_ASSERT(panel && !panel->hidden);
    moc_tick(moc_control(panel, OPTC_REFORGED_HEROES));
    T_STREQ(Cvar_String("r_reforged_heroes", ""), "0");
    moc_leave(NULL);
    quality = OptionsPage_Find(UI_FindFrame("OptionsControlLayer"), "Quality", "Panel");
    T_ASSERT(UI_GetCurrentScreen() == &optionsMenuScreen && panel->hidden && quality && !quality->hidden);
    T_STREQ(Cvar_String("r_reforged_heroes", ""), "1");
    T_STREQ(Cvar_String("fs_reforged", ""), "1");
    panel = moc_reforged();
    T_ASSERT(moc_control(panel, OPTC_REFORGED_HEROES)->ui_flags & UIFLAG_CHECKED);
    moc_tick(moc_control(panel, OPTC_REFORGED_ICONS));
    moc_leave("OKButton");
    T_ASSERT(panel->hidden && !quality->hidden);
    T_STREQ(Cvar_String("r_reforged_icons", ""), "0");
    moc_leave("CancelButton");
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    T_ASSERT(moc_holds(moc_before));
    moc_end(&saved);
}
