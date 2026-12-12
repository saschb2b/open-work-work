/*
 * ed_object_undo.h - the name an Object Editor edit has in the Edit menu's Undo and Redo (ed_object_undo.c,
 * docs/editor/object-filter.md): "Footman: Gold Cost 135 -> 100" for a field set or reset, "Delete Unit: Guard" for an
 * edit of a whole object, where every edit was "Object Editor". ed_object.c's Ed_ObjEdit names each edit through these.
 */
#ifndef ed_object_undo_h
#define ed_object_undo_h

#include "ed_object.h"

/* What an edit changes, as Ed_ObjEdit's arguments give it: the object (NULL for one the edit makes, whose id and base
 * are known after it), the field set or reset at a level (NULL for an edit of a whole object) and, for an edit of a
 * whole object, its Edit menu item (OK_NEW, OK_PASTE, OK_DELETE, OK_RESETSEL). */
typedef struct {
    edObj_t const *o;
    w3ObjField_t const *f;
    uint32_t level, id, base;
    edObjKindText_t act;
} edObjUndo_t;

/* Before the edit: the field's value as the list shows it and the object's name, which the edit may change. */
void Ed_ObjUndoBefore(edObjUndo_t const *u);
/* After the document took the edit: its name, with the value it has now. */
void Ed_ObjUndoName(edObjUndo_t const *u, char *out, size_t size);

#endif
