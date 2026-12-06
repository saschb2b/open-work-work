/*
 * ed_filecmd.h - an edit of whole map files (ed_filecmd.c): the Import Manager's and the Sound Editor's (CMD_FILES).
 * The edit holds each file it touched as its bytes before and after, or as absent, so one command covers a file that
 * joins the archive, leaves it, is renamed or changes: war3map.imp with an imported file, war3map.w3s with the
 * regions (war3map.w3r) that name a renamed or deleted sound. ed_doc.c runs and drops it, ed_ui.c names it in the
 * Edit menu, ed_import.c and ed_sound.c make it.
 */
#ifndef ed_filecmd_h
#define ed_filecmd_h

#include "ed_props.h"

#define ED_FILES_MAX 4 // files one edit holds: war3map.imp and the imported file under its old and its new path, or
                       // war3map.w3s and war3map.w3r

/* CMD_FILES: per file its name and its two states, before the edit and after it (held: the map has the file; bytes:
 * what it encodes to, or holds raw), and the title the Edit menu names the edit by. The command owns them. */
struct edFiles {
    struct {
        char *name;
        edBytes_t state[2];
        bool held[2];
    } file[ED_FILES_MAX];
    uint32_t count;
    edString_t title;
};

/* Before a change: the named files as they are (count at most ED_FILES_MAX; a name the map lacks is noted as absent).
 * False, logged, when one does not encode or memory runs out; then no edit is under way. */
bool Ed_FilesBegin(cstring_t const *names, uint32_t count);
/* After it: what differs from Begin's states becomes one edit named title, already applied; nothing differs, no edit.
 * Pointers to the document's files (the layers' lists) are taken again. */
void Ed_FilesEnd(edString_t title);
void Ed_FilesApply(struct edFiles const *f, bool forward);
void Ed_FilesFree(struct edFiles *f);
/* Whether such an edit, or its undo, added, removed or replaced a file of the archive since the last save: a save
 * then packs a new archive even when every decoded file writes its old bytes. Ed_FilesSaved forgets it. */
bool Ed_FilesTouched(void);
void Ed_FilesSaved(void);

#endif
