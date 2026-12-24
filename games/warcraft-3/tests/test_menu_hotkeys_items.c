/* test_menu_hotkeys_items.c — "Items and army" of the Options' Hotkeys page
 * (games/warcraft-3/menu/screens/options_command_keys.c, docs/games/warcraft-3/hotkey-editor.md#items-and-army): the six
 * item slots and the army key with their keys in words, both presets, a key of the player's own with Alt or Ctrl, a key
 * in use named before it is taken, and a key taken away. The bindings are a table here; the client's own are
 * test_keys.c's and client/cl_player_bindings_test.inc's. */
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "client/keys.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MHI_ITEMS "menu_hotkeys race 4" // the Race popup's fifth item

static struct { int key; uint32_t mods; char binding[48]; } mhi_binds[32]; /* key 0: a free row */
static uint32_t mhi_writes; /* how often config.cfg was written */

static cstring_t mhi_get(int key, uint32_t mods) {
    FOR_LOOP(i, 32) if (mhi_binds[i].key == key && mhi_binds[i].mods == mods && key) return mhi_binds[i].binding;
    return "";
}

static void mhi_set(int key, uint32_t mods, cstring_t binding) {
    FOR_LOOP(i, 32) if (mhi_binds[i].key == key && mhi_binds[i].mods == mods) mhi_binds[i].key = 0;
    if (!binding) return;
    FOR_LOOP(i, 32) {
        if (mhi_binds[i].key) continue;
        mhi_binds[i].key = key, mhi_binds[i].mods = mods;
        snprintf(mhi_binds[i].binding, sizeof(mhi_binds[i].binding), "%s", binding);
        return;
    }
}

static bool mhi_of(cstring_t binding, int *key, uint32_t *mods) {
    FOR_LOOP(i, 32) {
        if (!mhi_binds[i].key || strcmp(mhi_binds[i].binding, binding)) continue;
        *key = mhi_binds[i].key, *mods = mhi_binds[i].mods;
        return true;
    }
    return false;
}

static bool mhi_label(int key, uint32_t mods, string_t out, uint32_t size) {
    cstring_t const held = mods & KEY_MOD_ALT ? "Alt+" : mods & KEY_MOD_CTRL ? "Ctrl+" : "";
    bool const pad = key >= K_KP_0 && key <= K_KP_9;
    snprintf(out, size, "%s%s%c", held, pad ? "Num " : "", pad ? '0' + key - K_KP_0 : key >= 'a' && key <= 'z' ? key - 32 : key);
    return pad || (key > ' ' && key < 127);
}

static void mhi_run(cstring_t text) { if (!strcmp(text, "writeconfig\n")) mhi_writes++; }
static void mhi_user_path(cstring_t rel, string_t out, uint32_t size) { snprintf(out, size, "build/tests/mhi_none_%s", rel); }

/* The page on "Items and army" with the shipped keys of the slots, a control group's Alt+3 and no key for the army. */
static void mhi_open(void) {
    static int const pad[] = { K_KP_7, K_KP_8, K_KP_4, K_KP_5, K_KP_1, K_KP_2 };
    char command[32];
    test_glue_setup();
    memset(mhi_binds, 0, sizeof(mhi_binds)), mhi_writes = 0;
    mi.Key_GetBinding = mhi_get, mi.Key_SetBinding = mhi_set, mi.Key_OfCommand = mhi_of, mi.Key_Label = mhi_label;
    mi.UserPath = mhi_user_path;
    FOR_LOOP(i, 6) snprintf(command, sizeof(command), "cmd inventory %u", (unsigned)i), mhi_set(pad[i], 0, command);
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_options_hotkeys");
    test_glue_tick(1000);
    mi.Cmd_ExecuteText = mhi_run;
    Cmd_ExecuteString(MHI_ITEMS);
}

static void mhi_close(menuImport_t const *saved) {
    Cmd_ExecuteString("menu_hotkeys race 0");
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    mi = *saved;
}

/* A key press as the menu hands it to the screen; whether the page took it. */
static bool mhi_press(int key, uint32_t mods) { return optionsMenuScreen.take_key(key, mods); }

static cstring_t mhi_text(cstring_t name) {
    frameDef_t const *frame = UI_FindFrame(name);
    return frame && frame->Text ? frame->Text : "";
}

static uint32_t mhi_items(cstring_t text) {
    frameDef_t const *menu = UI_FindFrame("HotkeysKindPopupMenuMenu");
    FOR_LOOP(i, menu ? menu->Menu.ItemCount : 0) if (!strcmp(menu->Menu.Items[i].text, text)) return i + 1;
    return 0;
}

/* A race's rows make room: the presets stand where its Units row was, the slots in the inventory's order below. */
TEST(menu_hotkeys_items, the_slots_and_the_army_are_shown_with_their_keys) {
    menuImport_t const saved = mi;
    rect_t first, second, third, army, words;
    mhi_open();
    T_STREQ(mhi_text("HotkeysKindLabel"), "Item keys:");
    T_ASSERT(UI_FindFrame("HotkeysUnitLabel")->hidden && UI_FindFrame("HotkeysCardLabel")->hidden);
    T_STREQ(mhi_text("HotkeysKey0"), "Num 7");
    T_STREQ(mhi_text("HotkeysKey1"), "Num 8");
    T_STREQ(mhi_text("HotkeysKey5"), "Num 2");
    T_STREQ(mhi_text("HotkeysKey6"), "Whole army: no key");
    T_ASSERT(!UI_FindFrame("HotkeysCell6")->hidden && UI_FindFrame("HotkeysCell7")->hidden);
    T_ASSERT(UI_FindFrame("HotkeysPlate0")->hidden); /* a word needs no plate: it stands beside the icon */
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("HotkeysCell0"), &first) &&
             UI_FrameLaidOutRect(UI_FindFrame("HotkeysCell1"), &second) &&
             UI_FrameLaidOutRect(UI_FindFrame("HotkeysCell2"), &third) &&
             UI_FrameLaidOutRect(UI_FindFrame("HotkeysCell6"), &army) &&
             UI_FrameLaidOutRect(UI_FindFrame("HotkeysKey0"), &words));
    T_FEQ(first.y, second.y, 0.0001f);
    T_FEQ(first.x, third.x, 0.0001f);
    T_FEQ(first.x, army.x, 0.0001f);
    T_ASSERT(words.x >= first.x + first.w && words.x + words.w <= second.x + 0.0001f);
    /* back to a race: its card again (the Peasant's, with Gather in the fifth cell), the letters in the corners */
    Cmd_ExecuteString("menu_hotkeys race 0");
    Cmd_ExecuteString("menu_hotkeys kind 1");
    T_STREQ(mhi_text("HotkeysKindLabel"), "Units:");
    T_ASSERT(!UI_FindFrame("HotkeysUnitLabel")->hidden);
    FOR_LOOP(i, UI_FindFrame("HotkeysUnitPopupMenuMenu")->Menu.ItemCount) {
        char unit[32];
        snprintf(unit, sizeof(unit), "menu_hotkeys unit %u", (unsigned)i);
        if (UI_FindFrame("HotkeysCell4")->hidden) Cmd_ExecuteString(unit);
    }
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("HotkeysKey4"), &words) &&
             UI_FrameLaidOutRect(UI_FindFrame("HotkeysCell4"), &first));
    T_FEQ(words.x + words.w, first.x + first.w, 0.0001f);
    T_ASSERT(words.x > first.x);
    mhi_close(&saved);
}

/* One pick moves all six slots, and the page names its own keys "My own" only when they are neither preset's. */
TEST(menu_hotkeys_items, a_preset_moves_all_six_slots) {
    menuImport_t const saved = mi;
    mhi_open();
    T_EQ(mhi_items("Number pad"), 1u);
    T_EQ(mhi_items("My own"), 0u);
    Cmd_ExecuteString("menu_hotkeys items 1");
    T_STREQ(mhi_get('1', KEY_MOD_ALT), "cmd inventory 0");
    T_STREQ(mhi_get('6', KEY_MOD_ALT), "cmd inventory 5");
    T_STREQ(mhi_get(K_KP_7, 0), ""); /* one key for a slot, the one the page shows */
    T_STREQ(mhi_text("HotkeysKey0"), "Alt+1");
    T_EQ(mhi_writes, 1u);
    T_ASSERT(!mhi_press('q', KEY_MOD_ALT)); /* nothing waits for a key */
    Cmd_ExecuteString("menu_hotkeys cell 2");
    T_ASSERT(mhi_press('q', KEY_MOD_ALT));
    T_STREQ(mhi_text("HotkeysKey2"), "Alt+Q");
    T_EQ(mhi_items("My own"), 3u);
    Cmd_ExecuteString("menu_hotkeys items 0");
    T_STREQ(mhi_text("HotkeysKey2"), "Num 4");
    T_STREQ(mhi_get('q', KEY_MOD_ALT), "");
    T_EQ(mhi_items("My own"), 0u);
    mhi_close(&saved);
}

/* A key the player gave to something else is not taken by one pick of a preset, but by a second. */
TEST(menu_hotkeys_items, a_preset_names_a_key_in_use_first) {
    menuImport_t const saved = mi;
    mhi_open();
    mhi_set('3', KEY_MOD_ALT, "group 3");
    Cmd_ExecuteString("menu_hotkeys items 1");
    T_NOT_NULL(strstr(mhi_text("HotkeysNote"), "Alt+3 is used for control group 3"));
    T_STREQ(mhi_text("HotkeysKey0"), "Num 7");
    T_EQ(mhi_writes, 0u);
    Cmd_ExecuteString("menu_hotkeys items 1");
    T_STREQ(mhi_get('3', KEY_MOD_ALT), "cmd inventory 2");
    T_STREQ(mhi_text("HotkeysKey0"), "Alt+1");
    mhi_close(&saved);
}

/* The army has no key of its own from the start; Alt held on the way to one is no key yet, Backspace takes it away. */
TEST(menu_hotkeys_items, the_army_gets_a_key_and_loses_it) {
    menuImport_t const saved = mi;
    mhi_open();
    Cmd_ExecuteString("menu_hotkeys cell 6");
    T_STREQ(mhi_text("HotkeysKey6"), "Whole army: ?");
    T_ASSERT(mhi_press(K_LALT, KEY_MOD_ALT));
    T_STREQ(mhi_text("HotkeysKey6"), "Whole army: ?");
    T_ASSERT(mhi_press('s', KEY_MOD_ALT));
    T_STREQ(mhi_text("HotkeysKey6"), "Whole army: Alt+S");
    T_STREQ(mhi_get('s', KEY_MOD_ALT), "cmd selectarmy");
    Cmd_ExecuteString("menu_hotkeys cell 6");
    T_ASSERT(mhi_press(K_ESCAPE, 0)); /* the page's, not Cancel's: Esc keeps the key */
    T_STREQ(mhi_text("HotkeysKey6"), "Whole army: Alt+S");
    Cmd_ExecuteString("menu_hotkeys cell 6");
    T_ASSERT(mhi_press(8, 0));
    T_STREQ(mhi_text("HotkeysKey6"), "Whole army: no key");
    T_STREQ(mhi_get('s', KEY_MOD_ALT), "");
    T_EQ(mhi_writes, 2u);
    mhi_close(&saved);
}

/* What a key does now is said before anything is saved, a letter's as the command card's; another key ends the question. */
TEST(menu_hotkeys_items, a_key_in_use_is_named_and_a_second_press_takes_it) {
    menuImport_t const saved = mi;
    mhi_open();
    Cmd_ExecuteString("menu_hotkeys cell 0");
    T_ASSERT(mhi_press('q', 0));
    T_NOT_NULL(strstr(mhi_text("HotkeysNote"), "Q is used for the command buttons"));
    T_ASSERT(mhi_press(K_KP_8, 0));
    T_NOT_NULL(strstr(mhi_text("HotkeysNote"), "Num 8 is used for item slot 2"));
    T_STREQ(mhi_text("HotkeysKey0"), "?");
    T_EQ(mhi_writes, 0u);
    T_ASSERT(mhi_press('q', 0)); /* asked about Num 8 last, so this asks again */
    T_EQ(mhi_writes, 0u);
    T_ASSERT(mhi_press('q', 0));
    T_STREQ(mhi_text("HotkeysKey0"), "Q");
    T_STREQ(mhi_get('q', 0), "cmd inventory 0");
    T_STREQ(mhi_get(K_KP_7, 0), "");
    /* its own key again is no question */
    Cmd_ExecuteString("menu_hotkeys cell 1");
    T_ASSERT(mhi_press(K_KP_8, 0));
    T_STREQ(mhi_text("HotkeysKey1"), "Num 8");
    mhi_close(&saved);
}
