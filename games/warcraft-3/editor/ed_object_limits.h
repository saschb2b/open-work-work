/*
 * ed_object_limits.h - a number field's limits made visible, and the edit without them (ed_object_limits.c,
 * docs/editor/object-limits.md): the Object Editor's value dialog says what minVal and maxVal allow, and Shift+Enter,
 * a Shift double click or the Edit menu's item opens it unbounded, as World Editor's Shift does. ed_object_ui.c calls
 * it; ed_object.c's Ed_ObjLimits and Ed_ObjSet hold the limits and the edit.
 */
#ifndef ed_object_limits_h
#define ed_object_limits_h

#include "ed_object.h"

/* The editor's own strings for it (ed_obj_limit_keys, UI\OpenWorkWorkEditStrings.txt): the Edit menu's item, and
 * what follows World Editor's "Enter a number" in the dialog: both limits ("%s" each), one alone, or none applying. */
typedef enum { OL_MODIFY, OL_RANGE, OL_MIN, OL_MAX, OL_NONE, OL_COUNT } edObjLimitText_t;

void Ed_ObjLimitsLoad(void);
cstring_t Ed_ObjLimitText(edObjLimitText_t t);
/* The limits the edit of a number field keeps to (free: that none apply), drawn beside World Editor's message;
 * the empty text for a field without limits. */
void Ed_ObjLimitLabel(edObj_t const *o, w3ObjField_t const *f, bool free, char *out, size_t size);

#endif
