/*
 * ed_ownstr.h - the editor's own strings (ed_ownstr.c): texts for what World Editor 1.29.2's data has no text for, by
 * their keys in UI\OpenWorkWorkEditStrings.txt (games/warcraft-3/share/UI). The Trigger Editor's tools
 * (ed_trigcheck.c, ed_trigrefs.c, ed_trigsearch.c) read theirs through it.
 */
#ifndef ed_ownstr_h
#define ed_ownstr_h

#include "ed_local.h"

/* Each of count keys' texts into out[i]; a key the file lacks is logged and shows as itself. */
void Ed_OwnStrings(cstring_t const *keys, uint32_t count, char (*out)[ED_MAX_STRING]);

#endif
