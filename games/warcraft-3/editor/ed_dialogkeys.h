/*
 * ed_dialogkeys.h - Return and Tab in the dialogs (ed_dialogkeys.c, docs/editor/dialog-keys.md), as Windows gives
 * them to World Editor's: Return presses the default button, Tab takes the keyboard to the next field. ed_ui.c's
 * Ed_Buttons, which every dialog draws its buttons with, asks once a frame; a dialog marks the fields that differ.
 */
#ifndef ed_dialogkeys_h
#define ed_dialogkeys_h

#include "ed_local.h"

/* What a field is that Tab or Return treat differently: one that cannot be edited, which Tab steps over, and one of
 * several lines, where Return breaks the line. */
typedef enum { FIELD_READONLY, FIELD_LINES, FIELD_MARKS } edFieldMark_t;

/* Right after a dialog's nk_edit_* call: marks that field for this frame. */
void Ed_FieldMark(edFieldMark_t mark);
/* In Ed_Buttons, after the dialog's fields: moves the keyboard when Tab was pressed; true when Return was pressed and
 * is the default button's. */
bool Ed_DialogKeys(void);
/* The start of a frame's window parts (Ed_UIFrame). */
void Ed_DialogKeysFrame(void);

#endif
