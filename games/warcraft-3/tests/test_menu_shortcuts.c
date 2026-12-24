/* test_menu_shortcuts.c — the keys of the menu's buttons, as measured in 1.29.2 (#3372): the white letter presses its
 * button, Tab walks along the buttons and Return or Space presses the one it stopped at. The letters were drawn and the
 * order was read from the FDFs, and no key but Escape and Return did anything. Most tests use the LAN screen for a new
 * game, whose fixture gives O, M, C and A to its four buttons. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "client/keys.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static uint32_t msc_clicks; /* click sounds played */

static void msc_sound(cstring_t name) { msc_clicks += !strcmp(name, "GlueScreenClick"); }

/* A key pressed and let go: captured_command holds what it ran, msc_clicks its click sounds. */
static cstring_t msc_key(int key, uint32_t mods) {
    menuExport_t const menu = M_GetAPI(mi);
    captured_command[0] = '\0', msc_clicks = 0;
    menu.KeyEvent(key, mods, true, 0);
    menu.KeyEvent(key, mods, false, 0);
    return captured_command;
}

static void msc_open(cstring_t command) {
    test_glue_setup();
    mi.PlaySoundByName = msc_sound;
    Cmd_ExecuteString(command);
    test_glue_tick(1000);
}

static void msc_close(menuImport_t const *saved) {
    UI_ClearEditFocus();
    Cmd_ExecuteString("menu_ingame");
    mi = *saved;
}

/* The frames Tab stops at from here on, as one line of names; each press draws the screen anew. */
static void msc_walk(string_t out, size_t size, uint32_t presses, uint32_t mods) {
    out[0] = '\0';
    FOR_LOOP(i, presses) {
        msc_key(K_TAB, mods);
        test_glue_tick(0);
        FOR_LOOP(j, MAX_UI_CLASSES)
            if (frames[j].inuse && (UI_HasTabFocus(&frames[j]) || UI_EditHasFocus(&frames[j])))
                snprintf(out + strlen(out), size - strlen(out), "%s ", frames[j].Name);
    }
}

TEST(menu_shortcuts, a_letter_presses_its_button_once) {
    menuImport_t saved = mi;
    msc_open("menu_startserver");
    frameDef_t *button = UI_FindFrameNear(UI_FindFrame("PlayButton"), "CancelButton");
    T_STREQ(button->Control.ShortcutKey, "A");
    T_ASSERT(button->OnClick[0]);
    T_STREQ(msc_key('a', 0), button->OnClick);
    T_EQ(msc_clicks, 1u);
    T_ASSERT(!(button->ui_flags & UIFLAG_PRESSED));
    T_STREQ(msc_key('a', KEY_MOD_SHIFT), button->OnClick); /* a capital is the same letter */
    T_STREQ(msc_key('a', KEY_MOD_CTRL), "");
    T_STREQ(msc_key('x', 0), ""); /* nobody's */
    T_EQ(msc_clicks, 0u);
    /* The name of a string stands for its text; one that is no single letter is no key. */
    snprintf(button->Control.ShortcutKey, sizeof(button->Control.ShortcutKey), "KEY_OF_NOBODY");
    T_STREQ(msc_key('k', 0), "");
    msc_close(&saved);
}

TEST(menu_shortcuts, a_hidden_or_grey_button_takes_no_letter) {
    menuImport_t saved = mi;
    msc_open("menu_startserver");
    frameDef_t *button = UI_FindFrameNear(UI_FindFrame("PlayButton"), "CancelButton");
    UI_SetEnabled(button, false);
    test_glue_tick(0);
    T_STREQ(msc_key('a', 0), "");
    UI_SetEnabled(button, true), UI_SetHidden(button, true);
    test_glue_tick(0);
    T_STREQ(msc_key('a', 0), "");
    UI_SetHidden(button, false);
    test_glue_tick(0);
    T_STREQ(msc_key('a', 0), button->OnClick);
    msc_close(&saved);
}

TEST(menu_shortcuts, letters_typed_in_a_box_and_keys_under_an_open_list_stay_there) {
    menuImport_t saved = mi;
    msc_open("menu_startserver");
    frameDef_t *box = NULL, *list = NULL, *button = UI_FindFrameNear(UI_FindFrame("PlayButton"), "CancelButton");
    rect_t rect;
    FOR_LOOP(i, MAX_UI_CLASSES) {
        if (!frames[i].inuse || !UI_FrameLaidOutRect(&frames[i], &rect)) continue;
        if (frames[i].Type == FT_GLUEEDITBOX || frames[i].Type == FT_EDITBOX) box = &frames[i];
        if (frames[i].Type == FT_GLUEPOPUPMENU || frames[i].Type == FT_POPUPMENU) list = &frames[i];
    }
    T_NOT_NULL(box);
    T_NOT_NULL(list);
    if (box && list) {
        UI_SetEditFocus(box);
        T_STREQ(msc_key('a', 0), "");
        UI_ClearEditFocus();
        UI_TogglePopup(list);
        T_ASSERT(UI_HasActivePopup());
        test_glue_tick(0);
        T_STREQ(msc_key('a', 0), "");
        UI_PopupCloseOnMiss();
        test_glue_tick(0);
        T_STREQ(msc_key('a', 0), button->OnClick);
    }
    msc_close(&saved);
}

/* Tab goes the way TabFocusNext names, past what it cannot press, and round at either end. The first press goes to the
 * default frame, in the LAN browser's fixture the name; where a name has no frame (the main menu's Single Player), it goes
 * to the next one of the file, which writes Load after Create. */
TEST(menu_shortcuts, tab_walks_along_the_buttons) {
    menuImport_t saved = mi;
    char names[256];
    msc_open("menu_multiplayer");
    msc_walk(names, sizeof(names), 6, 0);
    T_STREQ(names, "PlayerNameEditBox LoadButton CreateButton JoinButton CancelButton PlayerNameEditBox ");
    msc_walk(names, sizeof(names), 3, KEY_MOD_SHIFT);
    T_STREQ(names, "CancelButton JoinButton CreateButton ");
    UI_SetEnabled(UI_FindFrame("JoinButton"), false);
    test_glue_tick(0);
    msc_walk(names, sizeof(names), 3, 0);
    T_STREQ(names, "CancelButton PlayerNameEditBox LoadButton ");
    snprintf(UI_FindFrame("LoadButton")->Control.TabFocusNext, sizeof(UINAME), "NoSuchButton");
    UI_SetEnabled(UI_FindFrame("JoinButton"), true);
    test_glue_tick(0);
    msc_walk(names, sizeof(names), 2, 0);
    T_STREQ(names, "JoinButton CancelButton ");
    msc_close(&saved);
}

/* Return and Space press the button Tab stopped at, once: what opens then has no focus, and neither has the next screen. */
TEST(menu_shortcuts, return_and_space_press_the_stop) {
    menuImport_t saved = mi;
    int const keys[] = { K_ENTER, K_SPACE };
    msc_open("menu_multiplayer");
    frameDef_t *button = UI_FindFrame("LoadButton");
    FOR_LOOP(i, 2) {
        msc_key(K_TAB, 0), msc_key(K_TAB, 0);
        T_ASSERT(UI_HasTabFocus(button));
        T_STREQ(msc_key(keys[i], 0), button->OnClick);
        T_ASSERT(!UI_HasTabFocus(button));
        UI_ClearEditFocus();
    }
    msc_key(K_TAB, KEY_MOD_SHIFT), msc_key(K_TAB, KEY_MOD_SHIFT);
    T_ASSERT(!UI_HasTabFocus(NULL));
    Cmd_ExecuteString("menu_startserver"); /* the same screen in its other mode */
    test_glue_tick(1000), test_glue_tick(1000);
    T_ASSERT(UI_HasTabFocus(NULL));
    msc_close(&saved);
}
