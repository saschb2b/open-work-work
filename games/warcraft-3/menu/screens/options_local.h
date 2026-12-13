#ifndef OPTIONS_LOCAL_H
#define OPTIONS_LOCAL_H

/* The options screen's pages share these: options_menu.c owns the retail Gameplay, Video and Sound pages,
 * options_graphics.c the Video rows below Display and the Graphics page built from copies of them
 * (docs/video-and-graphics-options.md#options-rows). */

#include "../menu_local.h"
#include "../generated/options_menu.h"
#include "common/video_options.h"

void OptionsMenu_SetPopupItems(frameDef_t *popup, frameDef_t *menu, optionsMenuItem_t const *items, uint32_t count,
                               uint32_t selected);
void OptionsMenu_SetPopupCvar(frameDef_t *menu, cstring_t name);
uint32_t OptionsMenu_ItemOf(cstring_t name, optionsMenuItem_t const *items, uint32_t count, uint32_t fallback);
void OptionsMenu_InitRows(OptionsMenu_t const *menu);
void OptionsMenu_RefreshGamma(OptionsMenu_t const *menu);
void OptionsMenu_SetCheckBox(frameDef_t *frame, bool checked);
void OptionsMenu_InitPages(OptionsMenu_t const *menu);
void OptionsMenu_RefreshPages(OptionsMenu_t const *menu);

#define OPT_SLOTS 7 // rows; VideoPanel's popup rows below Display (opt_slots, options_graphics.c)
extern cstring_t const opt_slots[OPT_SLOTS];
frameDef_t *OptionsGfx_Find(frameDef_t *root, cstring_t prefix, cstring_t slot, cstring_t part);
frameDef_t *OptionsGfx_CopyVideoPanel(OptionsMenu_t const *menu, cstring_t prefix, frameDef_t *parent);
void OptionsGfx_PlaceRows(frameDef_t *panel, cstring_t prefix);

/* options_hotkeys.c: the Hotkeys page (docs/games/warcraft-3/hotkey-editor.md). */
void OptionsMenu_InitHotkeys(OptionsMenu_t const *menu);
void OptionsMenu_OpenHotkeys(void);
bool OptionsMenu_HotkeysKey(int key);

/* options_sound.c: the Sound page (docs/gameplay-and-sound-options.md). */
void OptionsMenu_InitSound(OptionsMenu_t const *menu);
void OptionsMenu_RefreshSound(OptionsMenu_t const *menu);

#endif
