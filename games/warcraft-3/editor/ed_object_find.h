/*
 * ed_object_find.h - finding an object and a field in the Object Editor (ed_object_find.c,
 * docs/editor/object-find.md): World Editor's View > Display Values As Raw Data, which shows ids beside the names
 * and the values as the files hold them, its Edit > Find, Find Next and Find Previous over the tab's objects with the
 * [FindDialog], and what ed_state says of the window for a script. ed_object_ui.c draws with these.
 */
#ifndef ed_object_find_h
#define ed_object_find_h

#include "ed_object.h"

/* An object as the tree and the new object dialog show it, and a field as the list names it and shows a value of it:
 * World Editor's texts, or in raw data the ids with them and the value as stored. */
void Ed_ObjRowText(edObj_t const *o, char *out, size_t size);
void Ed_ObjFieldText(uint32_t field, uint32_t level, char *out, size_t size);
void Ed_ObjValueText(w3ObjField_t const *f, cstring_t value, char *out, size_t size);
/* The menu items: the raw data toggle; Find's dialog, and the next or the previous object that holds its text. */
void Ed_ObjToggleRaw(void);
bool Ed_ObjIsRaw(void);
void Ed_ObjFindOpen(void);
void Ed_ObjFindNext(void);
void Ed_ObjFindPrev(void);
bool Ed_ObjCanFind(void);
bool Ed_ObjCanFindAgain(void);
void Ed_ObjFindDialog(void);
/* ed_state's keys for the window while it is open (nothing while it is closed), a space before each; the bytes
 * written. */
size_t Ed_ObjState(char *out, size_t size);

#endif
