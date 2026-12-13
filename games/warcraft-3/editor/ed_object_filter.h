/*
 * ed_object_filter.h - the Object Editor's field filter and its "modified" views (ed_object_filter.c,
 * docs/editor/object-filter.md), as Unreal Engine 5's Details panel has them: a text field above the field list
 * that keeps the rows whose label or field id holds its text, Ctrl+F into it whenever the window is open, a switch
 * that keeps only the changed fields, and one above the tree that keeps only the objects the map changes or adds.
 * ed_object_ui.c draws and walks the list through these; the texts are the editor's own
 * (UI\OpenWorkWorkEditStrings.txt).
 */
#ifndef ed_object_filter_h
#define ed_object_filter_h

#include "ed_object.h"

/* The editor's own strings for the Object Editor's additions (ed_obj_filter_keys): the filter's hint, its Edit menu
 * item, the two switches, the list's line when the filter keeps no row, and the names of an edit in the Edit menu's
 * Undo and Redo (ed_object_undo.c): a field's ("%s: %s %s -> %s": object, field, old and new value) and a whole
 * object's ("%s: %s": the Edit menu item, the object). */
typedef enum {
    OF_HINT, OF_MENU, OF_MODIFIED, OF_TREE, OF_NONE, OF_UNDO_FIELD, OF_UNDO_OBJECT, OF_COUNT
} edObjFilterText_t;

void Ed_ObjFilterLoad(void);
void Ed_ObjFilterClear(void);
cstring_t Ed_ObjFilterText(edObjFilterText_t t);
/* The row above the panes: the tree's switch over the tree, the filter's field and the list's switch over the list.
 * Called in the window, between the tabs and the panes; the pixels of height it took. */
float Ed_ObjFilterRow(void);
/* Whether the list shows a row (field, level) of an object, and the tree an object: the filter and the switches. */
bool Ed_ObjFilterKeeps(edObj_t const *o, uint32_t field, uint32_t level);
bool Ed_ObjFilterObj(edObj_t const *o);
/* Whether the map changes an object: a custom one always, a standard one when its record holds a modification. */
bool Ed_ObjChangedObj(edObj_t const *o);
/* The list's line when the filter keeps none of the object's rows (nothing when it keeps one, or filters nothing). */
void Ed_ObjFilterNone(uint32_t rows);
/* Ctrl+F's command: the window to the front and the keyboard in the filter, its text chosen. */
void Ed_ObjFilterFocus(void);
cstring_t Ed_ObjFilterMenuText(void);
/* Before the window is begun: in front while the filter has or is to get the keyboard. */
void Ed_ObjFilterHold(void);
/* While the filter has the keyboard: true for a key the text takes (no Object Editor or editor key acts on it), false
 * for the keys the window keeps (Up, Down, Enter, Ctrl+F). Ed_ObjShortcut asks first. */
bool Ed_ObjFilterKey(SDL_Event const *e);
/* Ctrl+F that no window took (ed_ui.c's Ed_Shortcut, last): into the filter while the window is open. */
bool Ed_ObjFilterCtrlF(SDL_Event const *e);
bool Ed_ObjFilterTyping(void);
/* The filter's text as it is, for the tests; empty: no filter. */
cstring_t Ed_ObjFilterQuery(void);

#endif
