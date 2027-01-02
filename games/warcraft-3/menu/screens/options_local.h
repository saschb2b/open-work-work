#ifndef OPTIONS_LOCAL_H
#define OPTIONS_LOCAL_H

/* The main menu's Options screen, shared by its sources: options_menu.c shows a page and answers the commands,
 * options_pages.c makes the pages and their buttons, options_controls.c keeps every control and its cvar in step,
 * options_hotkeys.c is the Hotkeys page and options_command_keys.c the keys of its item slots and army.
 * common/options_pages.h lists what stands on a page, for the in-game dialog too
 * (docs/design/patterns/options-pages.md). */

#include "../menu_local.h"
#include "../generated/options_menu.h"
#include "common/options_pages.h"

/* The pages without a button in the column, after options_pages[]: each opens from a button on another page and leads
 * back to it. */
enum { OPTIONS_HOTKEYS = OPTP_COUNT, OPTIONS_REFORGED, OPTIONS_PAGES };

/* options_menu.c */
void OptionsMenu_ShowPage(uint32_t page); /* an optionsPageId_t, or OPTIONS_HOTKEYS and on */
void OptionsMenu_SetPopupItems(frameDef_t *popup, frameDef_t *menu, optionsMenuItem_t const *items, uint32_t count,
                               uint32_t selected);
void OptionsMenu_SetPopupTitle(frameDef_t *popup, cstring_t text); /* where it is not the selected item's words */

/* options_pages.c */
optionsArt_t OptionsMenu_Art(OptionsMenu_t const *menu);
bool OptionsMenu_BuildPages(OptionsMenu_t const *menu);

/* options_controls.c */
void OptionsMenu_InitControls(OptionsMenu_t const *menu);
void OptionsMenu_RefreshControls(void);
void OptionsMenu_KeepSettings(void);
void OptionsMenu_PutBackSettings(void);
void OptionsMenu_KeepReforged(void); /* as Reforged Graphics opens, for its own Cancel */
void OptionsMenu_PutBackReforged(void);
void OptionsMenu_SetKept(optionsControlId_t id, cstring_t value);

/* options_hotkeys.c (docs/games/warcraft-3/hotkey-editor.md) */
void OptionsMenu_InitHotkeys(OptionsMenu_t const *menu);
void OptionsMenu_OpenHotkeys(void);
bool OptionsMenu_HotkeysKey(int key, uint32_t mods); /* mods: KEY_MOD_* */

/* options_command_keys.c: the keys of the item slots and of the whole army, for the Hotkeys page */
#define COMMAND_KEYS 7 // commands; the six item slots in the inventory's order, then the army key
#define COMMAND_KEY_PRESETS 2 // presets of the item slots' keys: the number pad, Alt and a digit
cstring_t CommandKeys_Icon(uint32_t which);
void CommandKeys_Words(uint32_t which, string_t out, uint32_t size);
void CommandKeys_Choose(uint32_t which);
bool CommandKeys_Press(int key, uint32_t mods);
uint32_t CommandKeys_Presets(optionsMenuItem_t items[COMMAND_KEY_PRESETS + 1], uint32_t *selected);
void CommandKeys_SetPreset(uint32_t preset);
void CommandKeys_Forget(void);
cstring_t CommandKeys_Note(void);

#endif
