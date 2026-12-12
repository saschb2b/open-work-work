/*
 * ed_search.h - Ctrl+K's search everywhere (ed_search.c, docs/editor/search.md): the Command Palette's provider for
 * the open map, as Unity Search's and Unreal's are. It finds the Object Editor's objects of every tab by name and id,
 * the placed units, doodads, regions and cameras by the names the Outliner shows, the triggers, their categories and
 * the global variables by name, each row with its kind; a pick opens what edits it. It also gives the palette the
 * File menu's Open and Save As (Ctrl+Shift+S). ed_workspace.c registers it once the palette is up.
 */
#ifndef ed_search_h
#define ed_search_h

void Ed_SearchInit(void);
void Ed_SearchShutdown(void);
/* ed_ui.c's File menu items, which the palette runs too. */
void Ed_CmdOpen(void);
void Ed_CmdSaveAs(void);

#endif
