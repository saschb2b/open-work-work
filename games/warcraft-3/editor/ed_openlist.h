/*
 * ed_openlist.h - the Open dialog's list by keyboard (ed_openlist.c, docs/editor/open-list.md): one row is the chosen
 * one, the arrow keys move it and Return or OK opens it. ed_ui.c's Ed_OpenDialog calls these around its list.
 */
#ifndef ed_openlist_h
#define ed_openlist_h

#include "ed_local.h"

/* Before the filter field is drawn: Up and Down move the chosen row (the field does not get them); a filter that
 * changed starts the choice anew. */
void Ed_OpenListKeys(cstring_t filter);
/* For each row drawn, top down: whether it is the chosen one. exact: its path is the filter's whole text. */
bool Ed_OpenListRow(cstring_t path, bool exact);
/* After the list's group ended: keeps the chosen row in view of a list high pixels high whose group is named id. */
void Ed_OpenListEnd(cstring_t id, float high);
/* What OK opens: the chosen row's map, or the typed text when the list is empty (a path the list does not hold). */
cstring_t Ed_OpenListPick(cstring_t typed);

#endif
