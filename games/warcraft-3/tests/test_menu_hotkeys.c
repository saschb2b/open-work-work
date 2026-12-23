/* test_menu_hotkeys.c — the Options' Hotkeys page (games/warcraft-3/menu/screens/options_hotkeys.c,
 * docs/games/warcraft-3/hotkey-editor.md) through its commands and key presses: Grid writes the player's
 * CustomKeys.txt and turns Custom Keyboard Shortcuts on, a player's own file is kept aside first, a click on a card
 * button and a key rebind it with the conflict named, and what was written is what the page shows when it opens
 * again, as after a restart. The data is the fixture archive's; the player's folder is files under build/tests/. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "games/warcraft-3/common/hotkeys.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static int (*mhk_glue_read)(cstring_t, void **);
static char mhk_custom_keys[8] = "0";

/* <home>/<rel> as one file of build/tests: the folder's slashes become underscores, so no folder has to be made. */
static void mhk_user_path(cstring_t rel, string_t out, uint32_t size) {
    snprintf(out, size, "build/tests/mhk_%s", rel);
    for (string_t p = out + strlen("build/tests/"); *p; p++) *p = *p == '/' ? '_' : *p;
}

static int mhk_read(cstring_t name, void **buf) {
    FILE *f = strncmp(name, "build/tests/mhk_", 16) ? NULL : fopen(name, "rb");
    long len;
    if (strncmp(name, "build/tests/mhk_", 16)) return mhk_glue_read(name, buf);
    *buf = NULL;
    if (!f) return -1;
    fseek(f, 0, SEEK_END), len = ftell(f), fseek(f, 0, SEEK_SET);
    if ((*buf = malloc((size_t)len + 1))) ((char *)*buf)[fread(*buf, 1, (size_t)len, f)] = '\0';
    fclose(f);
    return *buf ? (int)len : -1;
}

static bool mhk_write(cstring_t path, void const *data, int size) {
    FILE *f = fopen(path, "wb");
    bool const ok = f && fwrite(data, 1, (size_t)size, f) == (size_t)size;
    if (f) fclose(f);
    return ok;
}

static cstring_t mhk_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "cl_custom_keys") ? mhk_custom_keys : fallback; }
static void mhk_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "cl_custom_keys")) snprintf(mhk_custom_keys, sizeof(mhk_custom_keys), "%s", value);
}

/* A file of the player's folder, "" when there is none. */
static cstring_t mhk_file(cstring_t rel) {
    static char text[65536];
    PATHSTR path;
    FILE *f;
    mhk_user_path(rel, path, sizeof(path));
    text[0] = '\0';
    if ((f = fopen(path, "rb"))) text[fread(text, 1, sizeof(text) - 1, f)] = '\0', fclose(f);
    return text;
}

static void mhk_put(cstring_t rel, cstring_t text) {
    PATHSTR path;
    mhk_user_path(rel, path, sizeof(path));
    if (text) mhk_write(path, text, (int)strlen(text));
    else remove(path);
}

/* The Options screen on its Hotkeys page, reached by a click on the Gameplay page's Hotkeys button, with the fixture
 * data and a player's folder holding `file` (NULL: none). */
static void mhk_open(cstring_t file, cstring_t option) {
    frameDef_t const *button;
    test_glue_setup();
    mhk_glue_read = mi.FS_ReadFile;
    mi.FS_ReadFile = mhk_read, mi.UserPath = mhk_user_path, mi.FS_WriteFile = mhk_write;
    mi.Cvar_String = mhk_cvar, mi.Cvar_Set = mhk_set;
    snprintf(mhk_custom_keys, sizeof(mhk_custom_keys), "%s", option);
    mhk_put(HOTKEYS_FILE, file), mhk_put(HOTKEYS_BACKUP, NULL);
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    button = UI_FindFrame("HotkeysEditButton");
    /* OnClick is an inline array, never NULL: a button without a command has it empty (-Werror=address in CI) */
    T_ASSERT(button && button->OnClick[0]);
    Cmd_ExecuteString(button && button->OnClick[0] ? button->OnClick : "menu_options_hotkeys");
    test_glue_tick(1000);
}

/* The Peasant's command card: Human, Units, then the Peasant in the Unit popup (the fixture names no unit, so the
 * popup shows rawcodes). */
static void mhk_peasant(void) {
    frameDef_t const *units = UI_FindFrame("HotkeysUnitPopupMenuMenu");
    char command[64];
    Cmd_ExecuteString("menu_hotkeys race 0");
    Cmd_ExecuteString("menu_hotkeys kind 1");
    T_NOT_NULL(units);
    FOR_LOOP(i, units ? units->Menu.ItemCount : 0) {
        if (strcmp(units->Menu.Items[i].text, "hpea")) continue;
        snprintf(command, sizeof(command), "menu_hotkeys unit %u", (unsigned)i);
        Cmd_ExecuteString(command);
        return;
    }
    T_ASSERT(!"the Unit popup lists the Peasant");
}

static cstring_t mhk_key(uint32_t cell) {
    char name[32];
    frameDef_t const *key;
    snprintf(name, sizeof(name), "HotkeysKey%u", (unsigned)cell);
    key = UI_FindFrame(name);
    return key && key->Text ? key->Text : "";
}

static void mhk_close(menuImport_t const *saved) {
    mhk_put(HOTKEYS_FILE, NULL), mhk_put(HOTKEYS_BACKUP, NULL);
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    mi = *saved;
}

/* The page has no tab: a button on the Gameplay page, on the Custom Keyboard Shortcuts row right of its label, opens it,
 * and OK and Cancel lead back to Gameplay (owner decision, PR #1279). */
TEST(menu_hotkeys, gameplay_row_opens_the_page_and_ok_returns) {
    menuImport_t const saved = mi;
    frameDef_t const *button;
    rect_t row, label, rect;
    mhk_open(NULL, "0");
    button = UI_FindFrame("HotkeysEditButton");
    T_ASSERT(!UI_FindFrame("HotkeysButton") && !UI_FindFrame("HotkeysBackdrop"));
    T_ASSERT(!UI_FindFrame("HotkeysPanel")->hidden && UI_FindFrame("GameplayPanel")->hidden);
    T_STREQ(UI_FindFrame("OKButton")->OnClick, "menu_options_gameplay");
    T_STREQ(UI_FindFrame("CancelButton")->OnClick, "menu_options_gameplay");
    Cmd_ExecuteString(UI_FindFrame("OKButton")->OnClick);
    test_glue_tick(667), test_glue_tick(1), test_glue_tick(1000), test_glue_tick(1000); /* out, swap, in, landed */
    T_ASSERT(UI_FindFrame("HotkeysPanel")->hidden && !UI_FindFrame("GameplayPanel")->hidden);
    T_STREQ(UI_FindFrame("OKButton")->OnClick, "menu_options_apply");
    T_STREQ(UI_FindFrame("CancelButton")->OnClick, "menu_options_cancel");
    T_ASSERT(button && button->Parent == UI_FindFrame("GameplayPanel") && !button->hidden);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("CustomKeysCheckBox"), &row) &&
             UI_FrameLaidOutRect(UI_FindFrame("CustomKeysLabel"), &label) && button && UI_FrameLaidOutRect(button, &rect));
    T_ASSERT(rect.x >= label.x + label.w && fabsf((rect.y + rect.h / 2) - (row.y + row.h / 2)) < 0.0001f); /* on the row */
    mhk_close(&saved);
}

static void mhk_run(cstring_t text) { if (strcmp(text, "\n")) Cmd_ExecuteString(text); }

/* The page writes the player's file at once, so the option it turns on with it is not Cancel's to put back: the Gameplay
 * page's checkbox shows it, and it is still on when the visit is cancelled. Escape is each page's Cancel: from here back
 * to Gameplay, from there out of Options. */
TEST(menu_hotkeys, the_option_it_turns_on_outlives_cancel) {
    menuImport_t const saved = mi;
    mhk_open(NULL, "0");
    mi.Cmd_ExecuteText = mhk_run;
    T_ASSERT(!(UI_FindFrame("CustomKeysCheckBox")->ui_flags & UIFLAG_CHECKED));
    Cmd_ExecuteString("menu_hotkeys layout 1");
    optionsMenuScreen.key_event(27, true);
    test_glue_tick(667), test_glue_tick(1), test_glue_tick(1000), test_glue_tick(1000); /* out, swap, in, landed */
    T_ASSERT(UI_FindFrame("HotkeysPanel")->hidden && !UI_FindFrame("GameplayPanel")->hidden);
    T_ASSERT(UI_FindFrame("CustomKeysCheckBox")->ui_flags & UIFLAG_CHECKED);
    optionsMenuScreen.key_event(27, true);
    test_glue_tick(667), test_glue_tick(1), test_glue_tick(1000), test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    T_STREQ(mhk_custom_keys, "1");
    mhk_close(&saved);
}

/* Grid writes the file with every button on its cell's letter and turns
 * the option on; the Peasant's card shows Gather (0,1) as A and Repair (1,1) as S. Classic turns it off again and
 * leaves the file alone. */
TEST(menu_hotkeys, grid_writes_the_file_and_shows_the_card) {
    menuImport_t const saved = mi;
    mhk_open(NULL, "0");
    T_ASSERT(!UI_FindFrame("HotkeysPanel")->hidden && UI_FindFrame("VideoPanel")->hidden);
    Cmd_ExecuteString("menu_hotkeys layout 1");
    T_STREQ(mhk_custom_keys, "1");
    T_ASSERT(!strncmp(mhk_file(HOTKEYS_FILE), HOTKEYS_MARK "Grid\n", strlen(HOTKEYS_MARK "Grid\n")));
    T_ASSERT(strstr(mhk_file(HOTKEYS_FILE), "[Ahar]\nHotkey=A\n") != NULL);
    mhk_peasant();
    T_STREQ(mhk_key(4), "A");
    T_STREQ(mhk_key(5), "S");
    T_ASSERT(!UI_FindFrame("HotkeysKey4")->hidden && !UI_FindFrame("HotkeysCell4")->hidden);
    Cmd_ExecuteString("menu_hotkeys layout 0");
    T_STREQ(mhk_custom_keys, "0");
    T_STREQ(mhk_key(4), "G"); /* the data's again */
    T_ASSERT(strstr(mhk_file(HOTKEYS_FILE), "[Ahar]\nHotkey=A\n") != NULL);
    mhk_close(&saved);
}

/* An upgrade's Art is a list, one icon for each level (Strength of the Wild on the Hunter's Hall): the button shows the
 * first, where the whole list as one file name was a pink square (#3243). The player's file stands in for the data. */
TEST(menu_hotkeys, a_button_with_an_icon_for_each_level_shows_the_first) {
    menuImport_t const saved = mi;
    frameDef_t const *cell;
    mhk_open("[Ahar]\nArt=Icons\\LevelOne.blp,Icons\\LevelTwo.blp,Icons\\LevelThree.blp\n", "1");
    mhk_peasant();
    cell = UI_FindFrame("HotkeysCell4");
    T_ASSERT(cell && !cell->hidden);
    if (cell) T_STREQ(UI_TextureName(cell->Texture.Image), "Icons\\LevelOne.blp");
    mhk_close(&saved);
}

/* A player's own CustomKeys.txt is kept as CustomKeys.bak.txt before Grid replaces it, and the page says so. */
TEST(menu_hotkeys, grid_keeps_the_players_own_file) {
    menuImport_t const saved = mi;
    mhk_open("[hpea]\nHotkey=P\n", "1");
    Cmd_ExecuteString("menu_hotkeys layout 1");
    T_STREQ(mhk_file(HOTKEYS_BACKUP), "[hpea]\nHotkey=P\n");
    T_ASSERT(strstr(UI_FindFrame("HotkeysNote")->Text, "CustomKeys.bak.txt") != NULL);
    mhk_close(&saved);
}

/* A click on Repair and the A key: Repair takes A, the file says so and becomes Custom, both buttons show their key
 * marked and the note names the conflict; Esc while waiting keeps the key. Opened again, as after a restart, the page
 * shows what the file holds. The keys come as the client sends them: A is the letter of the screen's Cancel too. */
TEST(menu_hotkeys, a_rebound_button_warns_of_a_conflict_and_is_kept) {
    menuImport_t const saved = mi;
    mhk_open(NULL, "0");
    Cmd_ExecuteString("menu_hotkeys layout 1");
    mhk_peasant();
    test_glue_tick(1000), test_glue_tick(1000); /* no key counts before the page has landed */
    Cmd_ExecuteString("menu_hotkeys cell 5");
    T_STREQ(mhk_key(5), "?");
    M_GetAPI(mi).KeyEvent(27, 0, true, 0);
    T_STREQ(mhk_key(5), "S");
    Cmd_ExecuteString("menu_hotkeys cell 5");
    M_GetAPI(mi).KeyEvent('a', 0, true, 0);
    T_ASSERT(!strncmp(mhk_file(HOTKEYS_FILE), HOTKEYS_MARK "Custom\n", strlen(HOTKEYS_MARK "Custom\n")));
    T_ASSERT(strstr(mhk_file(HOTKEYS_FILE), "[Arep]\nHotkey=A\n") != NULL);
    T_STREQ(mhk_key(5), "|cffff4040A|r");
    T_STREQ(mhk_key(4), "|cffff4040A|r");
    T_ASSERT(strstr(UI_FindFrame("HotkeysNote")->Text, "Conflict") != NULL);
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_options_hotkeys");
    test_glue_tick(1000);
    mhk_peasant();
    T_STREQ(mhk_key(5), "|cffff4040A|r");
    mhk_close(&saved);
}
