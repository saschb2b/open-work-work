/*
 * ed_dropfile.c - files dropped onto the editor's window (ed_dropfile.h, docs/editor/drop-import.md). SDL sends a
 * drop as SDL_DROPBEGIN, one SDL_DROPFILE per file and SDL_DROPCOMPLETE; the host frees each path after the event, so
 * the paths are copied until the drop completes. The imports go through the Import Manager's Ed_ImportTree (a folder
 * as Import Files takes it) inside one batch (ed_batch.c), which puts their edits into the history as one CMD_GROUP.
 */
#include "ed_dropfile.h"
#include "ed_batch.h"
#include "ed_import.h"
#include "ed_import_files.h"
#include "ed_start.h"
#include "editor/edp.h"

/* The drop under way: the paths SDL_DROPFILE gave since SDL_DROPBEGIN, each the module's copy. */
static struct {
    ARRAY(char *, paths);
    bool open;
} eddf;

static bool Ed_DropIsMap(cstring_t path) {
    size_t const n = strlen(path);
    return n > 4 && (!strcasecmp(path + n - 4, ".w3m") || !strcasecmp(path + n - 4, ".w3x"));
}

/* The status bar and the log say why a drop's files were not taken. */
static void Ed_DropRefuse(cstring_t const *paths, uint32_t count, cstring_t why, bool maps) {
    FOR_LOOP(i, count) if (Ed_DropIsMap(paths[i]) == maps) fprintf(stderr, "editor: %s was dropped: %s\n", paths[i], why);
    snprintf(ed.status, sizeof(ed.status), "%s", why);
}

void Ed_DropFiles(cstring_t const *paths, uint32_t count) {
    uint32_t maps = 0, done = 0, tried = 0;
    char line[ED_MAX_STRING];
    FOR_LOOP(i, count) maps += Ed_DropIsMap(paths[i]);
    if (ed.dialog != DLG_NONE) {
        FOR_LOOP(i, count) fprintf(stderr, "editor: %s was dropped while a dialog is open; close it and drop again\n", paths[i]);
        return;
    }
    if (maps) {
        FOR_LOOP(i, count) if (Ed_DropIsMap(paths[i])) return (void)Ed_StartFile(paths[i]), Ed_DropRefuse(paths, count, ED_DROP_MIXED, false);
    }
    if (!ed.doc.open) return Ed_DropRefuse(paths, count, ED_DROP_NOMAP, false);
    Ed_BatchBegin();
    FOR_LOOP(i, count) done += Ed_ImportTree(paths[i], &tried); /* a folder counts the files in it */
    Ed_BatchClose();
    snprintf(line, sizeof(line), ED_DROP_DONE, done, tried);
    fprintf(stderr, "editor: %s\n", line);
    if (done) Ed_ImportOpen(), Edp_Toast(done == tried ? EDP_TOAST_SUCCESS : EDP_TOAST_WARNING, line);
    if (done == tried) snprintf(ed.status, sizeof(ed.status), "%s", line); /* else a refusal's error stays on it */
}

bool Ed_DropEvent(SDL_Event const *e) {
    if (e->type == SDL_DROPBEGIN) return eddf.open = true;
    if (e->type == SDL_DROPFILE && !eddf.open) return Ed_DropFiles((cstring_t[]){ e->drop.file }, 1), true;
    if (e->type == SDL_DROPFILE) {
        char *kept = strdup(e->drop.file), **grown = kept ? realloc(eddf.paths, (ARRAY_COUNT(eddf.paths) + 1) * sizeof(*grown)) : NULL;
        if (!grown) return fprintf(stderr, "editor: out of memory for the drop; %s is left out\n", e->drop.file), free(kept), true;
        eddf.paths = grown, eddf.paths[ARRAY_COUNT(eddf.paths)++] = kept;
        return true;
    }
    if (e->type != SDL_DROPCOMPLETE) return false;
    Ed_DropFiles((cstring_t const *)eddf.paths, ARRAY_COUNT(eddf.paths));
    FOR_LOOP(i, ARRAY_COUNT(eddf.paths)) free(eddf.paths[i]);
    free(eddf.paths), eddf.paths = NULL, ARRAY_COUNT(eddf.paths) = 0, eddf.open = false;
    return true;
}
