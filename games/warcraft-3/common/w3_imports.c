/*
 * w3_imports.c - a map's imported files (w3_imports.h, docs/editor/import-manager.md): war3map.imp and the archive's
 * files it names, changed together as World Editor 1.29.2's Import Manager changes them. A path is an archive name:
 * backslashes, compared without case.
 */
#include "games/warcraft-3/common/w3_imports.h"
#include "games/warcraft-3/common/w3_regions.h"
#include <stdlib.h>

void W3_ImportName(impEntry_t const *e, char *out, size_t size) {
    snprintf(out, size, "%s%s", W3_ImportStandard(e->flags) ? W3_IMPORT_DIR : "", e->path ? e->path : "");
}

impFile_t *W3_Imports(w3MapDoc_t *doc) {
    w3MapFile_t const *f = W3Map_Find(doc, "war3map.imp");
    return f ? f->data : NULL;
}

/* A path as the archive names it, slashes as backslashes, into out; whether it is one a file may take: not empty, no
 * longer than an archive name, not the name of a file the archive holds. */
static w3ImpResult_t W3I_Name(w3MapDoc_t *doc, cstring_t path, bool custom, char *out) {
    int const n = snprintf(out, W3_IMPORT_PATH, "%s%s", custom ? "" : W3_IMPORT_DIR, path);
    for (char *c = out; *c; c++)
        if (*c == '/') *c = '\\';
    if (!*path || n >= W3_IMPORT_PATH) return W3_IMP_TOO_LONG;
    return W3Map_Find(doc, out) ? W3_IMP_EXISTS : W3_IMP_OK;
}

w3ImpResult_t W3_ImportAdd(w3MapDoc_t *doc, cstring_t path, bool custom, uint8_t const *bytes, uint32_t size) {
    char name[W3_IMPORT_PATH], err[160];
    w3ImpResult_t const r = W3I_Name(doc, path, custom, name);
    if (r != W3_IMP_OK) return r;
    impFile_t *made = W3Map_Find(doc, "war3map.imp") ? NULL : calloc(1, sizeof(*made));
    if (made) made->version = W3_IMP_VERSION;
    if (made && !W3Map_AddData(doc, "war3map.imp", made)) return free(made), W3_IMP_NO_LIST;
    impFile_t *imp = W3_Imports(doc);
    impEntry_t *grown = imp ? realloc(imp->files, (ARRAY_COUNT(imp->files) + 1) * sizeof(*grown)) : NULL;
    if (grown) imp->files = grown;
    /* the entry holds the path without the folder World Editor's flag stands for */
    char *kept = grown ? W3_StrDup(name + (custom ? 0 : strlen(W3_IMPORT_DIR))) : NULL;
    w3MapFile_t file = { .name = name, .kind = W3F_RAW, .bytes = kept ? malloc(MAX(size, 1u)) : NULL, .bytes_count = size };
    if (file.bytes) memcpy(file.bytes, bytes, size);
    if (!file.bytes || !W3Map_Add(doc, &file, err, sizeof(err))) return free(kept), W3_IMP_NO_LIST; /* Add freed bytes */
    /* W3Map_Add moved the files: war3map.imp's struct stays where it was */
    grown[ARRAY_COUNT(imp->files)++] = (impEntry_t){ .flags = custom ? W3_IMP_CUSTOM : W3_IMP_STANDARD, .path = kept };
    return W3_IMP_OK;
}

w3ImpResult_t W3_ImportMove(w3MapDoc_t *doc, uint32_t index, cstring_t path, bool custom) {
    char old[W3_IMPORT_PATH], name[W3_IMPORT_PATH];
    impFile_t *imp = W3_Imports(doc);
    if (!imp || index >= ARRAY_COUNT(imp->files)) return W3_IMP_NO_LIST;
    impEntry_t *e = &imp->files[index];
    W3_ImportName(e, old, sizeof(old));
    w3ImpResult_t const r = W3I_Name(doc, path, custom, name);
    w3MapFile_t *file = W3Map_Find(doc, old);
    bool const same = !strcasecmp(old, name); /* only the flag or the letters' case changes: the file is its own */
    if (r == W3_IMP_TOO_LONG || (r == W3_IMP_EXISTS && !same)) return r;
    char *kept = W3_StrDup(name + (custom ? 0 : strlen(W3_IMPORT_DIR))), *named = file ? W3_StrDup(name) : NULL;
    if (!kept || (file && !named)) return free(kept), free(named), W3_IMP_NO_LIST;
    if (file) free(file->name), file->name = named;
    else fprintf(stderr, "w3_imports: the map holds no %s, which war3map.imp lists\n", old);
    free(e->path);
    e->path = kept, e->flags = custom ? W3_IMP_CUSTOM : W3_IMP_STANDARD;
    return W3_IMP_OK;
}

void W3_ImportRemove(w3MapDoc_t *doc, uint32_t index) {
    char name[W3_IMPORT_PATH];
    impFile_t *imp = W3_Imports(doc);
    if (!imp || index >= ARRAY_COUNT(imp->files)) return;
    W3_ImportName(&imp->files[index], name, sizeof(name));
    w3MapFile_t *file = W3Map_Find(doc, name);
    if (file) W3Map_Remove(doc, file);
    else fprintf(stderr, "w3_imports: the map holds no %s, which war3map.imp lists\n", name);
    free(imp->files[index].path);
    memmove(&imp->files[index], &imp->files[index + 1], (ARRAY_COUNT(imp->files) - index - 1) * sizeof(*imp->files));
    ARRAY_COUNT(imp->files)--;
}

uint32_t W3_ImportUses(w3MapDoc_t *doc, cstring_t name) {
    w3MapFile_t const *fs = W3Map_Find(doc, "war3map.w3s"), *fi = W3Map_Find(doc, "war3map.w3i");
    w3sFile_t const *w3s = fs ? fs->data : NULL;
    w3iFile_t const *w3i = fi ? fi->data : NULL;
    uint32_t uses = w3i && w3i->loadModel && !strcasecmp(w3i->loadModel, name);
    FOR_LOOP(i, w3s ? ARRAY_COUNT(w3s->sounds) : 0) uses += w3s->sounds[i].path && !strcasecmp(w3s->sounds[i].path, name);
    return uses;
}
