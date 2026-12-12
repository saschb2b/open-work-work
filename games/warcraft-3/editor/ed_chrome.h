/*
 * ed_chrome.h - the toolbar's centred Test Map and right-hand dock toggles, and the top bar's widths (ed_chrome.c,
 * docs/editor/chrome.md). ed_ui.c lays out the left groups and calls these for the rest of the row.
 */
#ifndef ed_chrome_h
#define ed_chrome_h

#include "editor/edp.h"
#include "ed_local.h"

#define ED_SEARCH_W 220.0f // pixels; the top bar's Command Palette trigger: its hint, magnifier and Ctrl+K chip
#define ED_THEME_W 46.0f   // pixels; the top bar's Light / Dark toggle
#define ED_PLAY_PAD 30.0f  // pixels; Test Map's width beyond its label: the 16-pixel icon and the gaps around both
#define ED_DOCK_PAD 20.0f  // pixels; a dock toggle's width beyond its label

/* Test Map at the toolbar's centre, as Unity and Unreal put Play: its icon and label on a green-tinted button, faded
 * while it cannot run. True when clicked. Call it with the left groups laid out, in a static row. */
bool Ed_ChromePlay(uint32_t gl, cstring_t label, bool can);
/* The Outliner, Inspector and Console toggles, right-aligned in the rest of the row. */
void Ed_ChromeDocks(edpDock_t *dock);
/* The chosen palette button or toolbar tool: World Editor's SelectedButtonOverlay over it ([WorldEditColors], ed.picked),
 * with rounded corners and an accent outline so it reads as a modern toggle's on state. */
void Ed_ChromeMark(struct nk_rect r);
/* The status bar's dot left of the map's right-aligned text in cell: amber while the map has unsaved edits, green
 * once saved, as an editor's title bar or status bar marks a dirty document. Nothing without a map. */
void Ed_ChromeSaved(struct nk_rect cell, cstring_t text);

#endif
