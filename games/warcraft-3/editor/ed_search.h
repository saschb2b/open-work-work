/*
 * ed_search.h - Ctrl+K's search everywhere (ed_search.c, docs/editor/search.md): the Command Palette's provider for
 * the open map, as Unity Search's and Unreal's are. It finds the Object Editor's objects of every tab by name and id,
 * the placed units, doodads, regions and cameras by the names the Outliner shows, the triggers, their categories and
 * the global variables by name, each row with its kind; a pick opens what edits it. It also gives the palette the
 * File menu's Open and Save As (Ctrl+Shift+S). ed_workspace.c registers it once the palette is up.
 */
#ifndef ed_search_h
#define ed_search_h

#include "ed_object.h"
#include "editor/edp_cmd.h"

/* Destination of a field hit. The palette index owns these keys until the next open. */
typedef struct {
    w3ObjKind_t kind;
    uint32_t id, base;
    uint8_t use;
} edSearchObject_t;

/* The platform's bounded result list shared by the map providers for this query. */
typedef struct {
    edpPaletteHit_t *hits;
    uint32_t *count, max;
} edSearchResults_t;

void Ed_SearchInit(void);
void Ed_SearchShutdown(void);
/* ed_ui.c's File menu items, which the palette runs too. */
void Ed_CmdOpen(void);
void Ed_CmdSaveAs(void);
void Ed_SearchBrush(edPalSection_t section, uint32_t row);
bool Ed_SearchPickObject(w3ObjKind_t kind, uint32_t id);
void Ed_SearchFields(edSearchResults_t *results, cstring_t query, edSearchObject_t *key, cstring_t name);
void Ed_SearchExtras(edSearchResults_t *results, cstring_t query);

#endif
