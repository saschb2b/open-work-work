/* test_menu_hotkeys_quick_cast.c — the Hotkeys page's per-ability Quick Cast (issue #2136,
 * docs/games/warcraft-3/hotkey-editor.md): a click on an ability's button shows a Quick Cast row for it, Default
 * (naming the Interface option's value), On or Off; On and Off are written to the player's CustomKeys.txt as
 * QuickCast=1 or 0 in the ability's section, Default takes the line away, and the page shows the choice again when it
 * opens, as after a restart. Space cycles the choice from the keyboard. A command's button has no row: commands keep
 * their click. The data is the fixture archive's; the player's folder is files under build/tests/. */
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "games/warcraft-3/common/hotkeys.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MQC_REPAIR 5 // cell; the Peasant's Repair (Buttonpos=1,1), an ability with a key
#define MQC_MOVE 0 // cell; the Peasant's Move, a command

static int (*mqc_glue_read)(cstring_t, void **);
static char mqc_custom_keys[8] = "0", mqc_quick_cast[8] = "0";

/* <home>/<rel> as one file of build/tests: the folder's slashes become underscores, so no folder has to be made. */
static void mqc_user_path(cstring_t rel, string_t out, uint32_t size) {
    snprintf(out, size, "build/tests/mqc_%s", rel);
    for (string_t p = out + strlen("build/tests/"); *p; p++) *p = *p == '/' ? '_' : *p;
}

static int mqc_read(cstring_t name, void **buf) {
    FILE *f = strncmp(name, "build/tests/mqc_", 16) ? NULL : fopen(name, "rb");
    long len;
    if (strncmp(name, "build/tests/mqc_", 16)) return mqc_glue_read(name, buf);
    *buf = NULL;
    if (!f) return -1;
    fseek(f, 0, SEEK_END), len = ftell(f), fseek(f, 0, SEEK_SET);
    if ((*buf = malloc((size_t)len + 1))) ((char *)*buf)[fread(*buf, 1, (size_t)len, f)] = '\0';
    fclose(f);
    return *buf ? (int)len : -1;
}

static bool mqc_write(cstring_t path, void const *data, int size) {
    FILE *f = fopen(path, "wb");
    bool const ok = f && fwrite(data, 1, (size_t)size, f) == (size_t)size;
    if (f) fclose(f);
    return ok;
}

static cstring_t mqc_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "cl_custom_keys") ? mqc_custom_keys : !strcmp(name, "cl_quick_cast") ? mqc_quick_cast : fallback;
}

static void mqc_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "cl_custom_keys")) snprintf(mqc_custom_keys, sizeof(mqc_custom_keys), "%s", value);
}

/* The player's CustomKeys.txt, "" when there is none. */
static cstring_t mqc_file(void) {
    static char text[65536];
    PATHSTR path;
    FILE *f;
    mqc_user_path(HOTKEYS_FILE, path, sizeof(path));
    text[0] = '\0';
    if ((f = fopen(path, "rb"))) text[fread(text, 1, sizeof(text) - 1, f)] = '\0', fclose(f);
    return text;
}

static void mqc_put(cstring_t text) {
    PATHSTR path;
    mqc_user_path(HOTKEYS_FILE, path, sizeof(path));
    if (text) mqc_write(path, text, (int)strlen(text));
    else remove(path);
}

/* The Peasant's card on the Hotkeys page: Human, Units, then the Peasant in the Unit popup (rawcodes: the fixture
 * names no unit). */
static void mqc_peasant(void) {
    frameDef_t const *units = UI_FindFrame("HotkeysUnitPopupMenuMenu");
    char command[64];
    Cmd_ExecuteString("menu_options_hotkeys");
    test_glue_tick(1000);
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

/* The Options screen with the fixture data, a player's folder holding `file` (NULL: none) and the Interface page's
 * Quick Cast at `quick`, on the Peasant's card. */
static void mqc_open(cstring_t file, cstring_t quick) {
    test_glue_setup();
    mqc_glue_read = mi.FS_ReadFile;
    mi.FS_ReadFile = mqc_read, mi.UserPath = mqc_user_path, mi.FS_WriteFile = mqc_write;
    mi.Cvar_String = mqc_cvar, mi.Cvar_Set = mqc_set;
    snprintf(mqc_custom_keys, sizeof(mqc_custom_keys), "%s", file ? "1" : "0");
    snprintf(mqc_quick_cast, sizeof(mqc_quick_cast), "%s", quick);
    mqc_put(file);
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    mqc_peasant();
}

static void mqc_close(menuImport_t const *saved) {
    mqc_put(NULL);
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    mi = *saved;
}

/* The Quick Cast row's label, hidden or not, and the popup's shown item. */
static frameDef_t const *mqc_label(void) { return UI_FindFrame("HotkeysQuickCastLabel"); }
static cstring_t mqc_shown(void) {
    frameDef_t const *title = UI_PopupTitleTextFrame(UI_FindFrame("HotkeysQuickCastMenu"));
    return title && title->Text ? title->Text : "";
}

/* Repair's row: Default names the Interface option, On writes QuickCast=1 beside the section's keys and turns Custom
 * Keyboard Shortcuts on (the file is only read with it), Off writes 0, Default takes the line away. Opened again, the
 * page shows the file's choice. Move's button has no row. */
TEST(menu_hotkeys_quick_cast, an_abilitys_choice_is_written_to_the_file_and_shown_again) {
    menuImport_t const saved = mi;
    frameDef_t const *items;
    mqc_open(NULL, "0");
    Cmd_ExecuteString("menu_hotkeys cell " BZ_XSTR(MQC_MOVE));
    T_ASSERT(mqc_label() && mqc_label()->hidden);
    Cmd_ExecuteString("menu_hotkeys cell " BZ_XSTR(MQC_REPAIR));
    T_ASSERT(mqc_label() && !mqc_label()->hidden);
    T_STREQ(mqc_label()->Text, "Quick Cast:");
    T_STREQ(mqc_shown(), "Default (Off)");
    T_NOT_NULL(items = UI_FindFrame("HotkeysQuickCastPopupMenuMenu"));
    T_EQ(items ? items->Menu.ItemCount : 0, 3u);
    T_STREQ(items && items->Menu.ItemCount == 3 ? items->Menu.Items[1].text : "", "On");
    T_STREQ(items && items->Menu.ItemCount == 3 ? items->Menu.Items[2].text : "", "Off");
    Cmd_ExecuteString("menu_hotkeys quickcast 1");
    T_ASSERT(strstr(mqc_file(), "[Arep]\nQuickCast=1\n") != NULL);
    T_STREQ(mqc_custom_keys, "1");
    T_STREQ(mqc_shown(), "On");
    T_ASSERT(strstr(UI_FindFrame("HotkeysNote")->Text, "Quick Cast on for Repair only") != NULL); /* the file's, now */
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    mqc_peasant();
    Cmd_ExecuteString("menu_hotkeys cell " BZ_XSTR(MQC_REPAIR));
    T_STREQ(mqc_shown(), "On");
    Cmd_ExecuteString("menu_hotkeys quickcast 2");
    T_ASSERT(strstr(mqc_file(), "[Arep]\nQuickCast=0\n") != NULL);
    T_STREQ(mqc_shown(), "Off");
    Cmd_ExecuteString("menu_hotkeys quickcast 0");
    T_NULL(strstr(mqc_file(), "QuickCast"));
    T_STREQ(mqc_shown(), "Default (Off)");
    mqc_close(&saved);
}

/* An old file without the key loads as before (Default, its keys kept), Default names the option when it is on, and
 * Space cycles Default, On, Off from the keyboard once the button is chosen, also after Esc stopped its waiting for a
 * key; without a chosen ability the page leaves Space alone. */
TEST(menu_hotkeys_quick_cast, an_old_file_loads_and_space_cycles_the_choice) {
    menuImport_t const saved = mi;
    mqc_open("[Arep]\nHotkey=A\n", "1");
    Cmd_ExecuteString("menu_hotkeys cell " BZ_XSTR(MQC_REPAIR));
    T_STREQ(mqc_shown(), "Default (On)");
    T_ASSERT(strstr(UI_FindFrame("HotkeysNote")->Text, "Space sets its Quick Cast") != NULL);
    menuExport_t const menu = M_GetAPI(mi);
    test_glue_tick(1000), test_glue_tick(1000); /* no key counts before the page has landed */
    menu.KeyEvent(27, 0, true, 0);
    T_ASSERT(!mqc_label()->hidden);
    T_ASSERT(strstr(UI_FindFrame("HotkeysNote")->Text, "follows the Interface page's Quick Cast (On)") != NULL);
    menu.KeyEvent(' ', 0, true, 0);
    T_ASSERT(strstr(mqc_file(), "[Arep]\nQuickCast=1\nHotkey=A\n") != NULL); /* below the header, the key kept */
    menu.KeyEvent(' ', 0, true, 0);
    T_ASSERT(strstr(mqc_file(), "QuickCast=0\n") != NULL);
    menu.KeyEvent(' ', 0, true, 0);
    T_NULL(strstr(mqc_file(), "QuickCast"));
    T_ASSERT(strstr(mqc_file(), "[Arep]\nHotkey=A\n") != NULL);
    Cmd_ExecuteString("menu_hotkeys unit 0");
    T_ASSERT(mqc_label()->hidden);
    menu.KeyEvent(' ', 0, true, 0);
    T_NULL(strstr(mqc_file(), "QuickCast"));
    mqc_close(&saved);
}
