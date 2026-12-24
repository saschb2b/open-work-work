/*
 * r_model_file.h - the file behind a model's name, for both loaders: R_LoadModel (r_game.c) on the main thread and
 * R_DecodeModel (r_game_async.c) on a worker.
 */
#ifndef R_MODEL_FILE_H
#define R_MODEL_FILE_H

#include "renderer/r_local.h"
#include <ctype.h>
#include <strings.h>

static inline bool R_W3IsMdx(void const *data, int size) {
    return data && size >= (int)sizeof(uint32_t) && *(uint32_t const *)data == ID_MDLX;
}

/* Reads the first `stem` characters of name with ".mdx" behind them. */
static inline int R_W3ReadMdx(cstring_t name, size_t stem, void **out) {
    PATHSTR path = { 0 };
    stem = MIN(stem, sizeof(path) - sizeof(".mdx"));
    memcpy(path, name, stem);
    memcpy(path + stem, ".mdx", sizeof(".mdx"));
    return ri.FS_ReadFile(path, out);
}

/* Reads the file a table, a model or a map names: as it is named, else the .mdx of that name, since the tables write
 * .mdl, .MDL or no end for the .mdx of the archives. Only then the .mdx without the name's last digit, for a variation
 * that has no file of its own (HeroArcher1.mdl). The digit went first, so ObsidianStatueCrumble2.mdl of SpawnData.slk
 * gave ObsidianStatueCrumble.mdx, whose pieces lie for 12 s in place of 3.9 (#3333), and an Infernal's second and
 * third stone gave the first. Returns the size and sets *out, which the caller frees; below 0 there is none. */
static inline int R_W3ReadModelFile(cstring_t name, void **out) {
    cstring_t base = name, dot;
    int size = ri.FS_ReadFile(name, out);
    for (cstring_t p = name; *p; p++) if (*p == '\\' || *p == '/') base = p + 1;
    dot = strrchr(base, '.');
    size_t const stem = dot ? (size_t)(dot - name) : strlen(name);

    if (size >= 0 && *out && (!dot || strcasecmp(dot, ".mdl") || R_W3IsMdx(*out, size))) return size;
    if (size >= 0 && *out) ri.FS_FreeFile(*out); /* the text of an .mdl beside its .mdx */
    *out = NULL;
    size = dot && !strcasecmp(dot, ".mdx") ? -1 : R_W3ReadMdx(name, stem, out);
    return size < 0 && stem && isdigit((unsigned char)name[stem - 1]) ? R_W3ReadMdx(name, stem - 1, out) : size;
}

#endif
