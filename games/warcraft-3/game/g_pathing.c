#include "g_local.h"

#include "games/warcraft-3/common/w3_pathing.h"

/* A pathing texture as the game stores it; the decoder is shared with the map editor, which builds
 * war3map.wpm from the same files (w3_pathing.c). */
pathTex_t *LoadTGA(uint8_t const* mem, size_t size) { return W3_ReadPathTex(mem, size, gi.MemAlloc); }

/* Lays one edit over the terrain cell; the caller rebakes static obstacles once for all of them. */
static void apply_terrain_path_edit(terrainPathEdit_t const *edit) {
    CM_SetTerrainPathingFlags(&edit->at, edit->blocked, true);
    CM_SetTerrainPathingFlags(&edit->at, edit->opened, false);
}

/* SetTerrainPathable changes the map's own pathing, one 32-unit cell per call. The edit is kept per cell because a
 * load reads war3map.wpm again and must redo it, and static obstacles are rebaked at once so the next order already
 * routes around a new wall. */
bool G_SetTerrainPathable(vec2_t const *at, uint8_t mask, bool blocked) {
    int32_t const cell = CM_SetTerrainPathingFlags(at, mask, blocked);
    uint32_t const count = ARRAY_COUNT(level.terrain_paths);
    terrainPathEdit_t *edit = NULL, *grown;
    if (cell < 0) return false;
    FOR_EACH_ARRAY(terrainPathEdit_t, it, level.terrain_paths) if (it->cell == cell) edit = it;
    if (!edit) {
        if (!(grown = gi.MemAlloc((count + 1) * sizeof(*grown)))) {
            fprintf(stderr, "G_SetTerrainPathable: no memory for %u edited cells\n", (unsigned)count + 1);
            return false;
        }
        if (count) memcpy(grown, level.terrain_paths, count * sizeof(*grown));
        SAFE_DELETE(level.terrain_paths, gi.MemFree);
        level.terrain_paths = grown;
        edit = grown + ARRAY_COUNT(level.terrain_paths)++;
        *edit = MAKE(terrainPathEdit_t, .at = *at, .cell = cell);
    }
    edit->blocked = blocked ? edit->blocked | mask : edit->blocked & ~mask;
    edit->opened = blocked ? edit->opened & ~mask : edit->opened | mask;
    CM_BakeStaticObstacles();
    return true;
}

/* A load replaces the edits with the saved ones and lays them over the terrain it just read; LoadGame rebakes. */
bool G_SetTerrainPathEdits(terrainPathEdit_t const *edits, uint32_t count) {
    G_ClearTerrainPathEdits();
    if (!count) return true;
    if (!(level.terrain_paths = gi.MemAlloc(count * sizeof(*edits)))) return false;
    memcpy(level.terrain_paths, edits, count * sizeof(*edits));
    ARRAY_COUNT(level.terrain_paths) = count;
    FOR_EACH_ARRAY(terrainPathEdit_t, it, level.terrain_paths) apply_terrain_path_edit(it);
    return true;
}

/* Map replacement and shutdown free the list; the terrain it changed goes with the map. */
void G_ClearTerrainPathEdits(void) {
    SAFE_DELETE(level.terrain_paths, gi.MemFree);
    ARRAY_COUNT(level.terrain_paths) = 0;
}
