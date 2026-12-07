/*
 * ed_own.h - the editor's own strings (ed_own.c): the texts of what the editor has beyond World Editor 1.29.2, from
 * the shipped UI\OpenWorkWorkEditStrings.txt (games/warcraft-3/share), never from C (docs/editor.md).
 */
#ifndef ed_own_h
#define ed_own_h

#include "ed_local.h"

/* count strings of [OpenWorkWorkEditStrings] by their keys, each into its ED_MAX_STRING bytes of out, in one read of
 * the file. A key the file lacks is logged and shows as the key itself, as World Editor's do. */
void Ed_OwnTexts(cstring_t const *keys, char (*out)[ED_MAX_STRING], uint32_t count);

#endif
