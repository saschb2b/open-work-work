/*
 * ed_viewsel.h - the Edit menu's View Selection (ed_viewsel.c, docs/editor/view-selection.md): ed_ui.c's Edit menu
 * runs it.
 */
#ifndef ed_viewsel_h
#define ed_viewsel_h

#include "ed_local.h"

#define ED_VIEWSEL_KEY SDLK_HOME // plain; shown as WESTRING_HOTKEY_HOME

void Ed_LoadViewEntireMap(stbIniCache_t const *ini);
void Ed_CmdViewSelection(void);
void Ed_CmdViewEntireMap(void);
void Ed_ViewEntireMapMenu(void);

#endif
