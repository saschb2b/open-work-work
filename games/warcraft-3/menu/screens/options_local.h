#ifndef OPTIONS_LOCAL_H
#define OPTIONS_LOCAL_H

/* The options screen's pages share these: options_menu.c owns the retail Gameplay, Video and Sound pages,
 * options_graphics.c the Video rows below Display and the Graphics page built from copies of them
 * (docs/video-and-graphics-options.md#options-rows). */

#include "../menu_local.h"
#include "../generated/options_menu.h"

/* One popup entry: the text shown (a GlobalStrings key or plain text) and the value its cvar takes. */
typedef struct {
    cstring_t text;
    int32_t value;
} optionsMenuItem_t;

void OptionsMenu_SetPopupItems(frameDef_t *popup, frameDef_t *menu, optionsMenuItem_t const *items, uint32_t count,
                               uint32_t selected);
void OptionsMenu_SetPopupCvar(frameDef_t *menu, cstring_t name);
uint32_t OptionsMenu_ItemOf(cstring_t name, optionsMenuItem_t const *items, uint32_t count, uint32_t fallback);
void OptionsMenu_TakePlace(frameDef_t *row, frameDef_t const *slot, frameDef_t const *from, frameDef_t const *to);
void OptionsMenu_InitRows(OptionsMenu_t const *menu);
void OptionsMenu_RefreshGamma(OptionsMenu_t const *menu);
void OptionsMenu_SetCheckBox(frameDef_t *frame, bool checked);
void OptionsMenu_InitPages(OptionsMenu_t const *menu);
void OptionsMenu_RefreshPages(OptionsMenu_t const *menu);

#endif
