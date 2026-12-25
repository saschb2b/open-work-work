#ifndef WC3_SESSION_SAVE_FILE_H
#define WC3_SESSION_SAVE_FILE_H

#include "g_local.h"

/* The file under a save (session/save_file.c): written beside it and put in its place once it is whole. */
typedef struct {
    cstring_t filename;
    PATHSTR temporary;
    bool lasting; /* a save must survive the computer losing power, a copy for another machine need not */
} saveFile_t;

FILE *G_OpenSaveFile(saveFile_t *save);
bool G_CloseSaveFile(saveFile_t const *save, FILE *f, bool whole);

#endif
