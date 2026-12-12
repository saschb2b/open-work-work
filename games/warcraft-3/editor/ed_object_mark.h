/*
 * ed_object_mark.h - what marks a changed value in the Object Editor (ed_object_mark.c, docs/editor/object-filter.md):
 * a bar in the changed colour at the left of each changed field's row and of each changed object's row in the tree,
 * and at the right of a changed field's row a button with World Editor's Undo icon that resets the field, as Unreal
 * Engine 5's Details panel has its reset arrow. ed_object_ui.c draws the rows through these.
 */
#ifndef ed_object_mark_h
#define ed_object_mark_h

#include "ed_object.h"

/* The reset button's icon, [WorldEditArt]'s ToolBarIcon_Undo of UI\WorldEditData.txt (NULL data: none); a missing key
 * is logged and the button draws Nuklear's left triangle. Ed_UIInit calls it with the toolbar's icons. */
void Ed_ObjMarkInit(stbIniCache_t const *data);
/* The changed colour's bar along the left edge of a row's rectangle, drawn over the row. */
void Ed_ObjMarkBar(struct nk_rect row);
/* The reset button in the row's next cell, with World Editor's Reset Field as its tooltip; true when clicked. */
bool Ed_ObjMarkReset(void);

#endif
