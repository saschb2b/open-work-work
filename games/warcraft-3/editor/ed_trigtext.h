/*
 * ed_trigtext.h - a parameter's value as World Editor's trigger text shows it (ed_trigtext.c,
 * docs/editor/trigger-functions.md): a TRIGSTR_ string as the map's war3map.wts holds it, a generated global by its
 * object's name with WESTRING_GENVAR_SUFFIX (" <gen>"): a region, a camera, a trigger, a placed unit, item or
 * destructable with its number.
 */
#ifndef ed_trigtext_h
#define ed_trigtext_h

#include "editor/edp.h"

/* value in words into out; false when it is shown as it is. */
bool Ed_TrigValueText(cstring_t value, char *out, size_t size);
/* Named region, camera or trigger choices for the given slot, ending at the first NULL. */
cstring_t Ed_TrigNamedValue(cstring_t type, uint32_t i, char *key);

#endif
