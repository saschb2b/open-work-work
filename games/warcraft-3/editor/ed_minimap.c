/*
 * ed_minimap.c - war3mapMap.blp and war3map.mmp follow a changed map (docs/editor/minimap.md). World Editor saves a map
 * with a minimap drawn from its terrain and placements and the icons of its gold mines, neutral buildings and start
 * locations; w3_minimap.c builds both as it does. A save that writes a new archive rebuilds them when the terrain, the
 * margins or a placement changed; a map saved unchanged keeps the archive as read (ed_doc.c), so its minimap too.
 */
#include "ed_local.h"
#include "ed_minimap.h"
#include "games/warcraft-3/common/w3_minimap.h"
#include <stdlib.h>

static w3MinimapTables_t ed_mm;
static bool ed_mm_loaded, ed_mm_read; /* read once; every table is there */

/* The files the minimap is built from. */
static cstring_t const ed_mm_sources[] = { "war3map.w3e", "war3map.w3i", "war3map.doo", "war3mapUnits.doo" };

void Ed_FreeMinimap(void) {
    if (ed_mm_loaded) W3_FreeMinimapTables(&ed_mm);
    ed_mm_loaded = ed_mm_read = false;
}

w3MinimapTables_t *Ed_MinimapTables(void) {
    if (!ed_mm_loaded) {
        ed_mm = (w3MinimapTables_t){ .read = Ed_PathTables()->read, .release = Ed_PathTables()->release };
        ed_mm_read = W3_LoadMinimapTables(&ed_mm), ed_mm_loaded = true;
    }
    return ed_mm_read ? &ed_mm : NULL;
}

void Ed_Minimap(void) {
    edDoc_t *doc = &ed.doc;
    bool changed = false;
    FOR_LOOP(i, sizeof(ed_mm_sources) / sizeof(*ed_mm_sources)) {
        w3MapFile_t const *file = W3Map_Find(&doc->map, ed_mm_sources[i]);
        changed |= file && W3Map_Changed(file);
    }
    if (!changed) return;
    w3MinimapTables_t *tables = Ed_MinimapTables();
    w3MapFile_t *pic = W3Map_Find(&doc->map, "war3mapMap.blp"), *mmp = W3Map_Find(&doc->map, "war3map.mmp");
    w3MapFile_t const *doo = W3Map_Find(&doc->map, "war3map.doo"), *units = W3Map_Find(&doc->map, "war3mapUnits.doo");
    /* TODO: World Editor writes both files into every map; one the map lacks is not added yet. */
    cstring_t why = !doc->w3i ? "its war3map.w3i is kept as read, so its margins are not known"
                    : !pic ? "it has no war3mapMap.blp" : !mmp ? "it has no war3map.mmp"
                    : !mmp->data ? "its war3map.mmp is kept as read"
                    : (doo && !doc->place[LAYER_DOODADS]) || (units && !doc->place[LAYER_UNITS])
                    ? "a placement file is kept as read" : !tables ? "the game data lacks a table it is built from"
                    : NULL;
    w3Minimap_t in = { .w3e = doc->w3e, .w3i = doc->w3i, .doo = doc->place[LAYER_DOODADS],
                       .units = doc->place[LAYER_UNITS] };
    w3Image_t *img = NULL;
    uint8_t *blp = NULL;
    uint32_t size = 0;
    mmpFile_t icons = { 0 };
    if (!why) W3_MinimapFor(tables, &in, doc->path);
    if (!why && (!(img = W3_BuildMinimap(&in)) || !W3_WriteBLPJpeg(img, W3_MINIMAP_QUALITY, &blp, &size)))
        why = "its picture does not build";
    if (!why && !W3_BuildMinimapIcons(&in, &icons)) why = "its icons do not build";
    free(img);
    if (why) {
        free(blp), free(icons.icons);
        fprintf(stderr, "editor: %s keeps its minimap as read: %s\n", doc->path, why);
        return;
    }
    mmpFile_t *held = mmp->data;
    free(pic->bytes), free(held->icons);
    pic->bytes = blp, ARRAY_COUNT(pic->bytes) = size;
    held->icons = icons.icons, ARRAY_COUNT(held->icons) = ARRAY_COUNT(icons.icons);
}
