/*
 * ed_tools.h - the toolbar's Selection Brush and module buttons, and the View menu's key for the pathing view
 * (ed_tools.c, docs/editor/toolbar.md). ed_we.c loads the tooltips with World Editor's strings, ed_ui.c loads the
 * icons with its own ([WorldEditArt]), draws the buttons before Test Map and hands it the keys.
 */
#ifndef ed_tools_h
#define ed_tools_h

#include "ed_local.h"

#define ED_TOOLS_MORE 8  // toolbar slots: a gap, Selection Brush, a gap, and five modules
#define ED_TOOL_W 22.0f  // pixels; a toolbar button: World Editor's 16-pixel icon with 3 pixels around it
#define ED_TOOL_GAP 8.0f // pixels; the gap between toolbar groups

void Ed_LoadTools(stbIniCache_t const *strings);
/* The buttons' icons from UI\WorldEditData.txt's [WorldEditArt] (NULL: the file did not read; ed_ui.c logged it). */
void Ed_ToolsInit(stbIniCache_t const *data);
/* The slots, in a toolbar row being laid out; modal: a dialog is up and no button runs. */
void Ed_ToolsMore(bool modal);
/* P on the map switches the pathing view; true when the key was its. */
bool Ed_ToolsKey(SDL_Event const *event);
/* The View menu's key column for an overlay's toggle: P beside Pathing, nothing beside the others. */
void Ed_ToolsViewKey(uint32_t layer);
/* ed_ui.c: one toolbar button, its tooltip while the pointer rests on it; one that cannot run is only its icon,
 * faded. True when it was clicked. */
bool Ed_ToolButton(uint32_t gl, cstring_t tip, bool can);

#endif
