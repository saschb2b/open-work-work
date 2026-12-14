/*
 * ed_prefs.h - World Editor's Preferences (ed_prefs.c, docs/editor/preferences.md): File > Preferences...
 * (WESTRING_MENU_EDITPREFS) and the Command Palette open it. Its one page so far is Test Map: Difficulty Level, Player
 * Profile, Use Fixed Random Seed and Copied Map File, as World Editor 1.29.2's [Prefs_TestMap]. A choice applies as it
 * is made and lasts as an archived cvar (ed_test_*); the page's Reset puts World Editor's defaults back.
 */
#ifndef ed_prefs_h
#define ed_prefs_h

#include "editor/edp.h"
#include "common/stb_slk.h"

#define ED_PREFS_ARGS 9 // arguments the Test Map page adds at most: three +set switches of three words each

/* World Editor's strings of the dialog and the preferences as the last session left them (ed_we.c). */
void Ed_LoadPrefs(stbIniCache_t const *strings);
/* File > Preferences... and the palette's Preferences: the dialog, on its Test Map page. */
void Ed_PrefsOpen(void);
/* The dialog while it is up (ed.dialog DLG_PREFS), from ed_ui.c's dialog dispatch. */
void Ed_PrefsFrame(void);
/* The Test Map page's +set arguments for the game into out (ED_PREFS_ARGS room), pointing into the module's storage;
 * how many: the difficulty always, the seed when not fixed, the profile when one is named (w3_testmap.h). */
uint32_t Ed_PrefsTestArgs(cstring_t *out);
/* The test copy's file name into out: Copied Map File with the map's extension, else base, the map's own name; false
 * when it does not fit. */
bool Ed_PrefsTestName(cstring_t base, char *out, size_t size);

#endif
