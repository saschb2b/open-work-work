/*
 * ed_object_newid.h - the id of a new custom object, chosen in the new object dialog (ed_object_newid.c,
 * docs/editor/object-new-id.md). World Editor 1.29.2 gives a new object the next free id and shows it nowhere before
 * the object exists; its versions from 1.31 let the id be typed. The dialog shows the id the object will get and takes
 * another. ed_object_ui.c draws the field in its dialog, ed_object.c's Ed_ObjOpNew asks whether an id may be used.
 */
#ifndef ed_object_newid_h
#define ed_object_newid_h

#include "ed_object.h"

/* The dialog opens: the field shows the id World Editor's rule gives, until another is typed. */
void Ed_ObjNewIdOpen(void);
/* The field beside the dialog's name, for a new object of base: World Editor's "ID" and four characters. Returns the
 * id to make the object with, 0 while what is typed cannot be one (the label is then red, with the reason on the
 * base label's line, and OK makes nothing); *enter: Enter was pressed in it. */
uint32_t Ed_ObjNewIdField(uint32_t base, bool *enter);
/* Whether a new object of base in file can have id: four ASCII letters or digits no object of the kind has, a unit's
 * first one in the case of its base's (a capital makes a hero). why (never NULL) is what is wrong, in the editor's
 * own words, which the dialog shows under the field. */
bool Ed_ObjNewIdFree(objFile_t const *file, uint32_t base, uint32_t id, cstring_t *why);

#endif
