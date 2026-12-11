/*
 * ed_object_limits.c - the Object Editor's limits made visible (ed_object_limits.h, docs/editor/object-limits.md).
 * World Editor 1.29.2 edits a field without its limits when Shift is held, and says so nowhere: a value typed past a
 * limit is changed without a word, and map makers learn of Shift from forum threads. The dialog names the limits, the
 * Edit menu has the unbounded edit as an item with its key.
 */
#include "ed_object_limits.h"
#include "ed_own.h"
#include <stdio.h>

static cstring_t const ed_obj_limit_keys[OL_COUNT] = {
    [OL_MODIFY] = "OWWSTRING_OE_MODIFYUNBOUNDED",
    [OL_RANGE] = "OWWSTRING_OE_LIMITS",
    [OL_MIN] = "OWWSTRING_OE_LIMIT_MIN",
    [OL_MAX] = "OWWSTRING_OE_LIMIT_MAX",
    [OL_NONE] = "OWWSTRING_OE_LIMITS_NONE",
};

static char ed_obj_limit_text[OL_COUNT][ED_MAX_STRING];

void Ed_ObjLimitsLoad(void) { Ed_OwnTexts(ed_obj_limit_keys, ed_obj_limit_text, OL_COUNT); }
cstring_t Ed_ObjLimitText(edObjLimitText_t t) { return ed_obj_limit_text[t]; }

void Ed_ObjLimitLabel(edObj_t const *o, w3ObjField_t const *f, bool free, char *out, size_t size) {
    cstring_t lim[2];
    char one[2 * ED_MAX_STRING], both[3 * ED_MAX_STRING];
    out[0] = '\0';
    if (!Ed_ObjLimits(o, f, lim)) return;
    edObjLimitText_t const t = free ? OL_NONE : lim[0] && lim[1] ? OL_RANGE : lim[0] ? OL_MIN : OL_MAX;
    Ed_ObjFill(one, sizeof(one), ed_obj_limit_text[t], lim[0] ? lim[0] : lim[1]);
    Ed_ObjFill(both, sizeof(both), one, lim[1] ? lim[1] : "");
    snprintf(out, size, "%s", t == OL_RANGE ? both : one);
}
