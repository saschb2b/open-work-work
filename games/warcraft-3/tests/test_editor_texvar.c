/*
 * test_editor_texvar.c - the map editor's Advanced > Reset Texture Variations (games/warcraft-3/editor/ed_terrain.c's
 * Ed_CmdResetVariations, docs/editor/tileset.md) with test_editor.h's hand. The fixture data's [TerrainCellRarity]
 * gives Reign of Chaos the cells 3, 16 and 17 and The Frozen Throne the cell 9 alone, which no retail file does, and
 * the menu item's text is each edition's own.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

#define TV_CELLS 31 // a version 11 vertex's ground variation: the low five bits of its detail byte

/* The edition a test runs in: its fs_expansion, its map, the menu's texts and the cells its data draws. */
static struct {
    cstring_t expansion, map, menu, item;
    uint32_t cells;
} const tv_editions[] = {
    { "0", TE_PATHING, "Erweitert-R", "Textur-Variationen neu-R", 1u << 3 | 1u << 16 | 1u << 17 },
    { "1", TE_PATHING_TFT, "Erweitert-X", "Textur-Variationen neu-X", 1u << 9 },
};

static uint32_t tv_ed;
static uint8_t *tv_orig; /* the map's vertices as it opened */

/* By mouse: the Advanced menu's item draws every vertex's ground variation anew from the edition's weights and
 * leaves the rest of the vertex (height, water, tile and flags, cliff variation, cliff byte) alone; one edit, which
 * the renderer is given; Undo puts every vertex back, Redo draws the same cells again. */
static void TV_Step(void) {
    w3eFile_t const *e = ed.doc.w3e;
    uint32_t changed = 0;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        if (!tv_orig) tv_orig = TE_Copy();
        if (TE_Click(tv_editions[tv_ed].menu)) te.stage++;
        break;
    case 1: if (TE_Click(tv_editions[tv_ed].item)) te.stage++, te.wait = 2; break;
    case 2:
        T_ASSERT(e->version == 11 && ed.doc.count == 1 && Ed_Dirty());
        FOR_LOOP(i, e->width * e->height) {
            w3eVertex_t was, now = e->verts[i];
            memcpy(&was, tv_orig + i * sizeof(was), sizeof(was));
            changed += was.detail != now.detail;
            T_ASSERT(tv_editions[tv_ed].cells >> (now.detail & TV_CELLS) & 1);
            was.detail &= (uint8_t)~TV_CELLS, now.detail &= (uint8_t)~TV_CELLS;
            T_ASSERT(!memcmp(&was, &now, sizeof(now)));
        }
        T_ASSERT(changed > 0);
        T_STREQ(te.update_name, "war3map.w3e");
        uint8_t *drawn = TE_Copy();
        Ed_Undo();
        T_ASSERT(!memcmp(Ed_Verts(), tv_orig, Ed_VertBytes()) && !Ed_Dirty());
        Ed_Redo();
        T_ASSERT(!memcmp(Ed_Verts(), drawn, Ed_VertBytes()));
        free(drawn);
        Ed_Undo(); /* unchanged, the editor closes without asking */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, reset_texture_variations_draws_every_ground_variation_anew) {
    FOR_LOOP(e, 2) {
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        tv_ed = e;
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 3u);
        free(tv_orig), tv_orig = NULL;
    }
    Cvar_Set("fs_expansion", "0");
}
