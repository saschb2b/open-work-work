/*
 * ed_overwrite.h - Save As onto a file that is already there (ed_overwrite.c, docs/editor/escape.md): World Editor's
 * question before the file is replaced. ed_ui.c's Save As dialog asks it and saves on Yes.
 */
#ifndef ed_overwrite_h
#define ed_overwrite_h

#include "ed_local.h"

/* Save As's OK on a map path: true when its file exists, and the question is up instead of the save. */
bool Ed_OverwriteAsk(cstring_t path);
void Ed_OverwriteFrame(void);
/* ed_ui.c: Save As under the name in its field, then what waited for the save (Open, New Map, Exit). */
void Ed_SaveAsNow(void);

#endif
