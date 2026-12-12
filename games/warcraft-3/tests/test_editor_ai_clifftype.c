/*
 * test_editor_ai_clifftype.c - ed_terrain's clifftype (games/warcraft-3/editor/ed_ai_terrain.c,
 * docs/editor/ai-bridge.md), through the live bridge's mailbox (client/cl_editor_bridge.c): the cliff type of every
 * vertex in the shape changes and nothing else does, so an AI re-skins cliffs over ground of mixed layers (a
 * Cityscape map's square city cliffs into dirt cliffs) without flattening it, as one undoable edit the viewport
 * redraws. cliff <layer> [cliff4cc] could only set the type together with one layer for the whole shape. A cliff the
 * map's tileset lacks is an error that changes nothing. On the pathing maps in both editions: cliff types CLdi and
 * CLgr, every vertex of type 0 on layer 2 but (2, 6), a layer up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

#define TCT_BUF 16384 // bytes; response.json read buffer, as test_editor_ai.c's
#define TCT_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)
#define TCT_RECT "rect -384 128 -128 384" /* vertices x 1-3 by y 5-7: layer 2 and (2, 6) on layer 3, all dry */

static struct { cstring_t expansion, map; } const tct_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t edition, sent, done, updates; /* the running edition; requests sent; history and renderer updates */
    bool waiting;
    uint8_t *copy; /* the vertices as the map opened */
    char bridge[TCT_PATH], resp[TCT_BUF];
} tct;

/* A request into the mailbox as tools/oww_editor.py writes it: request.cmd.tmp renamed to request.cmd. */
static void TCT_Send(cstring_t cmds) {
    char tmp[TCT_PATH + 32], dst[TCT_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tct.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tct.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:c%u\n%s\n", ++tct.sent, cmds);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tct.waiting = true, te.stage++;
}

/* response.json into tct.resp: whether it answers the last request. */
static bool TCT_Answered(void) {
    char path[TCT_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tct.bridge);
    snprintf(id, sizeof(id), "\"id\":\"c%u\"", tct.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tct.resp, 1, sizeof(tct.resp) - 1, f);
    fclose(f);
    tct.resp[n] = '\0';
    return strstr(tct.resp, id) != NULL;
}

static bool TCT_Has(cstring_t text) { return strstr(tct.resp, text) != NULL; }

/* Vertex (x, y) as it opened and as it is now differ in the cliff type at most, which is now type: the cliff byte
 * is a record's last in both formats (W3E_DecodeVertex), its high four bits the type and its low four the layer. */
static bool TCT_OnlyType(uint32_t x, uint32_t y, uint32_t type) {
    uint32_t const sz = Ed_VertSize();
    uint8_t const *was = Ed_Vert(tct.copy, x, y), *now = Ed_Vert(Ed_Verts(), x, y);
    return !memcmp(was, now, sz - 1) && (now[sz - 1] & 0x0F) == (was[sz - 1] & 0x0F) && now[sz - 1] >> 4 == type;
}

/* Every vertex of TCT_RECT holds type, its layer, height, water and flags as they were; no other vertex changed. */
static void TCT_Retyped(uint32_t type) {
    T_EQ(TE_Changed(tct.copy), 9u);
    for (uint32_t y = 5; y <= 7; y++)
        for (uint32_t x = 1; x <= 3; x++) T_ASSERT(TCT_OnlyType(x, y, type));
}

static void TCT_Step(void) {
    if (!ed.doc.open || (tct.waiting && !TCT_Answered())) return;
    tct.waiting = false;
    switch (te.stage) {
    case 0: /* mixed layers in the shape, all of cliff type 0 */
        tct.copy = TE_Copy();
        T_NOT_NULL(tct.copy);
        T_EQ(Ed_Vertex(2, 6).level, 3u);
        T_EQ(Ed_Vertex(1, 5).level, 2u);
        T_EQ(Ed_Vertex(2, 6).cliff, 0u);
        tct.done = ed.doc.done, tct.updates = te.updates;
        TCT_Send("ed_terrain " TCT_RECT " clifftype CLgr");
        break;
    case 1: /* the type only, as one edit the renderer got */
        T_ASSERT(TCT_Has("\"ok\":true") && TCT_Has("terrain changed=9 "));
        TCT_Retyped(1);
        T_EQ(ed.doc.done, tct.done + 1);
        T_ASSERT(te.updates > tct.updates);
        T_ASSERT(TE_RendererHasDoc());
        TCT_Send("ed_terrain " TCT_RECT " clifftype CYdi"); /* Cityscape's dirt cliff, not in this map's tileset */
        break;
    case 2: /* an error, and nothing changed */
        T_ASSERT(TCT_Has("\"ok\":false") && TCT_Has("error: ed_terrain: cliff CYdi is not in this map's tileset"));
        TCT_Retyped(1);
        T_EQ(ed.doc.done, tct.done + 1);
        TCT_Send("ed_undo");
        break;
    case 3: /* undone: the map as it opened */
        T_ASSERT(TCT_Has("\"ok\":true") && TCT_Has("undone 1"));
        T_EQ(TE_Changed(tct.copy), 0u);
        T_EQ(ed.doc.done, tct.done);
        TCT_Send("ed_terrain " TCT_RECT " clifftype 1"); /* a slot, as tile takes one */
        break;
    case 4:
        T_ASSERT(TCT_Has("\"ok\":true") && TCT_Has("terrain changed=9 "));
        TCT_Retyped(1);
        TCT_Send("ed_undo");
        break;
    case 5: /* the map as it opened, so it closes without asking to save */
        T_EQ(TE_Changed(tct.copy), 0u);
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_clifftype, clifftype_changes_only_the_cliff_type_of_the_shapes_vertices) {
    FOR_LOOP(e, sizeof(tct_editions) / sizeof(*tct_editions)) {
        memset(&tct, 0, sizeof(tct));
        tct.edition = e;
        Cvar_Set("fs_expansion", tct_editions[e].expansion);
        TE_Begin(TCT_Step);
        snprintf(tct.bridge, sizeof(tct.bridge), "%s/ai-clifftype-%u", te.home, e);
        Cvar_Set("ed_bridge", tct.bridge);
        TE_Run(tct_editions[e].map);
        T_EQ(te.stage, 6u);
        free(tct.copy);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
