/*
 * test_editor_ai_tileset.c - ed_tileset (games/warcraft-3/editor/ed_ai_tileset.c, docs/editor/ai-tileset.md): a ground
 * tile of another tileset added to the map's list as Modify Tileset's Add Tile does with Use custom tileset on, painted
 * with ed_terrain, saved and read back through the game's codecs, and removed as Remove Tile does, each one undoable
 * edit. The pathing map is tileset L with Ldrt and Lgrs, both cliff tiles; the fixture's Northrend snow Nsnw is the
 * foreign tile, unwalkable in Reign of Chaos only, so the rebuilt pathing tells the editions' Terrain.slk apart. What
 * Modify Tileset refuses (an id no tileset offers, a cliff tile, a tile the list has, a seventeenth tile, a tile it
 * does not have) changes nothing. The commands run from the command buffer in the host's real loop, as a bridge
 * request's lines do.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/war3map_vertices.h"

#define TT_PAINT "ed_terrain circle 256 -256 0 tile Nsnw" /* vertex (6, 2) of the pathing map, on Ldrt */

/* Each edition's map, where it is saved, and the pathing of a cell on Nsnw. */
static struct { cstring_t expansion, map, saved; uint8_t snow; } const tt_editions[] = {
    { "0", TE_PATHING, "Maps\\AI\\Tileset.w3m", WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE },
    { "1", TE_PATHING_TFT, "Maps\\AI\\Tileset.w3x", WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE },
};

static uint32_t const tt_ldrt = MAKEFOURCC('L', 'd', 'r', 't'), tt_lgrs = MAKEFOURCC('L', 'g', 'r', 's');
static uint32_t const tt_nsnw = MAKEFOURCC('N', 's', 'n', 'w');

static uint32_t tt_ran, tt_edition;
static uint8_t *tt_orig; /* the map's vertices as it opened */

/* Commands into the buffer, and a cvar set after them: they all ran when tt_done has the count. */
static void TT_Run(cstring_t cmds) {
    char text[512];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tt_done %u\n", cmds, ++tt_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

/* The map's ground tiles are ids, in order, and its custom flag is custom. */
static bool TT_Tiles(uint32_t const *ids, uint32_t n, bool custom) {
    w3eFile_t const *w3e = ed.doc.w3e;
    return ARRAY_COUNT(w3e->grounds) == n && !memcmp(w3e->grounds, ids, n * 4) && !w3e->custom == !custom;
}

/* The saved map's war3map.w3e through the game's reader: Nsnw is its third ground tile, the custom flag is on, and
 * vertex (6, 2) stands on it. */
static void TT_ReadSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tt_editions[tt_edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    bool const open = saved && W3Map_Open(&doc, saved, size, err, sizeof(err));
    T_ASSERT(open);
    if (!open) return free(saved);
    W3Map_Decode(&doc);
    w3MapFile_t const *f = W3Map_Find(&doc, "war3map.w3e");
    w3eFile_t const *w3e = f ? f->data : NULL;
    T_ASSERT(w3e && ARRAY_COUNT(w3e->grounds) == 3 && w3e->custom);
    if (w3e && ARRAY_COUNT(w3e->grounds) == 3) {
        uint32_t const at = 2 * w3e->width + 6;
        war3mapVertex_t v;
        W3E_DecodeVertex(w3e->version >= 12 ? (uint8_t const *)&w3e->verts12[at] : (uint8_t const *)&w3e->verts[at],
                         w3e->version, &v);
        T_EQ(w3e->grounds[2], tt_nsnw);
        T_ASSERT(v.ground == 2);
    }
    W3Map_Free(&doc);
    free(saved);
}

/* World Editor keeps a map to ED_MAX_TILES ground tiles: with full, the map's three and made-up ids after them, set
 * as Modify Tileset's OK sets lists; without, the three again. */
static void TT_Lists(bool full) {
    uint32_t ids[ED_MAX_TILES] = { tt_ldrt, tt_lgrs, tt_nsnw };
    for (uint32_t i = 3; i < ED_MAX_TILES; i++) ids[i] = MAKEFOURCC('Q', 'f', 'a', 'a' + i);
    edTileset_t set = { .tileset = 'L', .custom = 1, .grounds = ids, .cliffs = ed.doc.w3e->cliffs };
    ARRAY_COUNT(set.grounds) = full ? ED_MAX_TILES : 3, ARRAY_COUNT(set.cliffs) = ARRAY_COUNT(ed.doc.w3e->cliffs);
    T_ASSERT(Ed_SetTileset(&set));
}

static void TT_Step(void) {
    char cmds[256];
    if (Cvar_Integer("tt_done", 0) != (int)tt_ran || !ed.doc.open) return;
    if (!tt_orig) tt_orig = TE_Copy();
    switch (te.stage) {
    case 0: /* ed_terrain paints only a tile the map lists; what Modify Tileset refuses; a bad id; no such word */
        TT_Run("ed_tileset\n" TT_PAINT "\ned_tileset add Qxyz\ned_tileset add Ndrt\ned_tileset add Nsn\n"
               "ed_tileset remove Ldrt\ned_tileset remove Nsnw\ned_tileset swap Nsnw");
        break;
    case 1:
        T_EQ(ed.doc.count, 0u);
        T_ASSERT(TT_Tiles((uint32_t[]){ tt_ldrt, tt_lgrs }, 2, false));
        T_EQ(TE_Changed(tt_orig), 0u);
        TT_Run("ed_tileset add Nsnw\n" TT_PAINT "\ned_tileset add Nsnw");
        break;
    case 2: /* one tileset edit, the vertices where they were; one terrain edit; Nsnw again refused */
        T_ASSERT(ed.doc.count == 2 && ed.doc.history[0].kind == CMD_TILESET);
        T_ASSERT(TT_Tiles((uint32_t[]){ tt_ldrt, tt_lgrs, tt_nsnw }, 3, true));
        T_ASSERT(Ed_Vertex(6, 2).ground == 2 && Ed_Vertex(5, 2).ground == 0 && Ed_Vertex(2, 1).ground == 1);
        T_EQ(TE_Changed(tt_orig), 1u);
        T_EQ(TE_Cell(24, 8), tt_editions[tt_edition].snow);
        TT_Run("ed_undo 2");
        break;
    case 3: /* undo puts the lists, the vertex and the pathing back */
        T_ASSERT(TT_Tiles((uint32_t[]){ tt_ldrt, tt_lgrs }, 2, false));
        T_EQ(TE_Changed(tt_orig), 0u);
        T_EQ(TE_Cell(24, 8), TE_UNSET);
        TE_RemoveSaved(tt_editions[tt_edition].saved);
        snprintf(cmds, sizeof(cmds), "ed_redo 2\ned_saveas %s", tt_editions[tt_edition].saved);
        TT_Run(cmds);
        break;
    case 4: /* the game reads the tile and the vertex on it; a map of 16 ground tiles takes no seventeenth */
        T_ASSERT(!Ed_Dirty());
        TT_ReadSaved();
        TT_Lists(true);
        TT_Run("ed_tileset add Lrok");
        break;
    case 5:
        T_EQ(ARRAY_COUNT(ed.doc.w3e->grounds), (uint32_t)ED_MAX_TILES);
        T_EQ(ed.doc.count, 2u);
        TT_Lists(false);
        TT_Run("ed_tileset remove Nsnw");
        break;
    case 6: /* Remove Tile: the vertices on it take the list's first */
        T_ASSERT(TT_Tiles((uint32_t[]){ tt_ldrt, tt_lgrs }, 2, true));
        T_ASSERT(ed.doc.count == 3 && Ed_Vertex(6, 2).ground == 0 && Ed_Vertex(2, 1).ground == 1);
        T_EQ(TE_Cell(24, 8), WC3_PATH_UNSWIMMABLE);
        TT_Run("ed_undo");
        break;
    case 7: /* the map as saved, so it closes without asking */
        T_ASSERT(TT_Tiles((uint32_t[]){ tt_ldrt, tt_lgrs, tt_nsnw }, 3, true) && Ed_Vertex(6, 2).ground == 2);
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_tileset, ed_tileset_adds_a_foreign_tile_ed_terrain_paints_and_removes_it_undoably) {
    FOR_LOOP(e, sizeof(tt_editions) / sizeof(*tt_editions)) {
        tt_edition = e, tt_ran = 0;
        TE_Begin(TT_Step);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        Cvar_Set("tt_done", "0");
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 8u);
        TE_RemoveSaved(tt_editions[e].saved);
        free(tt_orig), tt_orig = NULL;
    }
    Cvar_Set("fs_expansion", "0");
}
