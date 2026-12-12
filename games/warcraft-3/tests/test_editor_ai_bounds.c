/*
 * test_editor_ai_bounds.c - ed_bounds (games/warcraft-3/editor/ed_ai_bounds.c, docs/editor/ai-bounds.md) through the
 * live bridge's mailbox (client/cl_editor_bridge.c), in Reign of Chaos and The Frozen Throne. Launch-resized.w3m is 64
 * by 32 tiles with its corner at -6144, -2048 and camera margins 6, 4, 4 and 4, the map edge and the pathing's
 * W3_PATH_EDGE on every tile outside them, as maptool -resize leaves it (games/warcraft-3/game.mk). The left margin
 * set to 2 opens the tiles 2 to 5 by 4 to 27: war3map.w3i's margins, playable area and camera bounds follow, the
 * strip's 96 vertices lose the map edge and nothing else changes, its pathing is built again, all one edit that undo
 * takes back byte for byte; the saved map reads back through the game's codecs. What the Size page's arrows refuse (a
 * negative margin, camera bounds out of order) and a map that cannot be resized change nothing.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_pathing.h"
#include "games/warcraft-3/common/w3_props.h"
#include "games/warcraft-3/common/war3map_vertices.h"

#define TB_BUF 16384     // bytes; response.json read buffer, as test_editor_ai.c's
#define TB_PATH 512      // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)
#define TB_EDGE_BYTE 3   // a war3map.w3e vertex's byte holding the map edge bit: the water word's high byte
#define TB_EDGE_BIT 0x40 // W3E_MAP_EDGE in that byte
#define TB_STRIP 96u     // vertices the opened strip holds: columns 2 to 5 by rows 4 to 27
#define TB_MAP "Maps\\Launch-resized.w3m"
#define TB_SAVED "Maps\\AI\\Bounds.w3m"
#define TB_UNDONE "Maps\\AI\\Unbounded.w3m"
#define TB_BEFORE "bounds size=64x32 margins=6,4,4,4 playable=54x24 area=-5376,-1536,1536,1536 " \
                  "camera=-4864,-1280,1024,1280 history=0/0"
#define TB_AFTER "bounds size=64x32 margins=2,4,4,4 playable=58x24 area=-5888,-1536,1536,1536 " \
                 "camera=-5376,-1280,1024,1280 history=1/1"

static cstring_t const tb_editions[] = { "0", "1" }; /* fs_expansion */

/* Tiles as x0, y0, x1, y1, inclusive: the strip the left margin opens, and the column of the margin that stays. */
static uint32_t const tb_strip[4] = { 2, 4, 5, 27 }, tb_kept[4] = { 1, 4, 1, 27 };

static struct {
    uint32_t sent;
    bool waiting;
    uint8_t *copy, *cells; /* the vertices and the pathing cells as the map opened */
    w3MapFile_t *doo;      /* war3map.doo, its struct taken away while a request runs */
    void *doodads;
    char bridge[TB_PATH], resp[TB_BUF];
} tb;

/* A request into the mailbox as tools/oww_editor.py writes it: request.cmd.tmp renamed to request.cmd. */
static void TB_Send(cstring_t cmds) {
    char tmp[TB_PATH + 32], dst[TB_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tb.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tb.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:b%u\n%s\n", ++tb.sent, cmds);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tb.waiting = true, te.stage++;
}

/* response.json into tb.resp: whether it answers the last request. */
static bool TB_Answered(void) {
    char path[TB_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tb.bridge);
    snprintf(id, sizeof(id), "\"id\":\"b%u\"", tb.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tb.resp, 1, sizeof(tb.resp) - 1, f);
    fclose(f);
    tb.resp[n] = '\0';
    return strstr(tb.resp, id) != NULL;
}

static bool TB_Has(cstring_t text) { return strstr(tb.resp, text) != NULL; }

/* Vertex (x, y) is as the map opened but for the map edge bit, which it has as edge says. */
static bool TB_Only(uint32_t x, uint32_t y, bool edge) {
    uint8_t const *was = Ed_Vert(tb.copy, x, y), *now = Ed_Vert(Ed_Verts(), x, y);
    FOR_LOOP(i, Ed_VertSize()) if ((was[i] ^ now[i]) & ~(i == TB_EDGE_BYTE ? TB_EDGE_BIT : 0)) return false;
    return !Ed_Vertex(x, y).mapedge == !edge;
}

/* Every pathing cell of the tiles t is the map edge's (edge), or none is. */
static bool TB_Edged(uint32_t const t[4], bool edge) {
    for (uint32_t y = t[1] * W3_PATH_SCALE; y < (t[3] + 1) * W3_PATH_SCALE; y++)
        for (uint32_t x = t[0] * W3_PATH_SCALE; x < (t[2] + 1) * W3_PATH_SCALE; x++)
            if ((TE_Cell(x, y) == W3_PATH_EDGE) != edge) return false;
    return true;
}

/* The vertices and the pathing as the map opened. */
static bool TB_AsOpened(void) {
    return !TE_Changed(tb.copy) && !memcmp(ed.doc.wpm->cells, tb.cells, ARRAY_COUNT(ed.doc.wpm->cells));
}

/* War3map.w3e's vertex (x, y) of a map read back. */
static war3mapVertex_t TB_Vertex(w3eFile_t const *e, uint32_t x, uint32_t y) {
    uint32_t const at = y * e->width + x;
    uint8_t const *raw = e->version >= 12 ? (uint8_t const *)&e->verts12[at] : (uint8_t const *)&e->verts[at];
    war3mapVertex_t v;
    W3E_DecodeVertex(raw, e->version, &v);
    return v;
}

/* The saved map through the game's codecs: the margins and the camera bounds after them, the opened strip's vertex
 * (3, 10) off the map edge and (1, 10), in the margin, on it. */
static void TB_ReadSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(TB_SAVED, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    bool const open = saved && W3Map_Open(&doc, saved, size, err, sizeof(err));
    T_ASSERT(open);
    if (!open) return free(saved);
    W3Map_Decode(&doc);
    w3MapFile_t const *fe = W3Map_Find(&doc, "war3map.w3e"), *fi = W3Map_Find(&doc, "war3map.w3i");
    w3eFile_t const *e = fe ? fe->data : NULL;
    w3iFile_t const *i = fi ? fi->data : NULL;
    T_ASSERT(e && i);
    if (e && i) {
        T_ASSERT(i->margins[0] == 2 && i->margins[1] == 4 && i->margins[2] == 4 && i->margins[3] == 4);
        T_ASSERT(i->width == 58 && i->height == 24 && W3_CameraFits(i, e));
        T_ASSERT(!TB_Vertex(e, 3, 10).mapedge && TB_Vertex(e, 1, 10).mapedge);
    }
    W3Map_Free(&doc);
    free(saved);
}

static void TB_Step(void) {
    if (!ed.doc.open || (tb.waiting && !TB_Answered())) return;
    tb.waiting = false;
    switch (te.stage) {
    case 0: /* the fixture: the strip on the map edge, in vertices and pathing */
        tb.copy = TE_Copy();
        tb.cells = malloc(ARRAY_COUNT(ed.doc.wpm->cells));
        memcpy(tb.cells, ed.doc.wpm->cells, ARRAY_COUNT(ed.doc.wpm->cells));
        T_ASSERT(Ed_Vertex(3, 10).mapedge && !Ed_Vertex(6, 10).mapedge && TB_Edged(tb_strip, true));
        TB_Send("ed_bounds");
        break;
    case 1:
        T_ASSERT(TB_Has("\"ok\":true") && TB_Has(TB_BEFORE));
        TB_Send("ed_bounds margins -1 4 4 4\ned_bounds margins 28 28 4 4\ned_bounds margins 6 4 14 14\n"
                "ed_bounds margins 2 4 4\ned_bounds edges 2 4 4 4\ned_bounds margins 6 4 4 4");
        break;
    case 2: /* what the arrows refuse, a bad request, and the margins the map has: no edit */
        T_ASSERT(TB_Has("\"ok\":false") && TB_Has("error: ed_bounds: margins -1 4 4 4 hold a negative margin"));
        T_ASSERT(TB_Has("error: ed_bounds: margins 28 28 4 4 leave the camera bounds no room: the playable area must "
                        "be over 8 tiles wide and 4 high"));
        T_ASSERT(TB_Has("error: ed_bounds: margins 6 4 14 14 leave the camera bounds no room"));
        T_ASSERT(TB_Has("error: usage: ed_bounds [margins <left> <right> <bottom> <top>]") && TB_Has(TB_BEFORE));
        T_ASSERT(TB_AsOpened() && ed.doc.count == 0);
        tb.doo = (w3MapFile_t *)W3Map_Find(&ed.doc.map, "war3map.doo"); /* the map keeps it as read */
        T_ASSERT(tb.doo && tb.doo->data);
        if (tb.doo) tb.doodads = tb.doo->data, tb.doo->data = NULL;
        TB_Send("ed_bounds margins 2 4 4 4");
        break;
    case 3: /* Ed_CanResize's reason */
        if (tb.doo) tb.doo->data = tb.doodads;
        T_ASSERT(TB_Has("\"ok\":false"));
        T_ASSERT(TB_Has("error: ed_bounds: the map cannot be resized: war3map.doo is kept as read"));
        T_ASSERT(TB_AsOpened() && ed.doc.count == 0);
        TB_Send("ed_bounds margins 2 4 4 4");
        break;
    case 4: /* one edit: the margins, the bounds, the strip's map edge and pathing, nothing else */
        T_ASSERT(TB_Has("\"ok\":true") && TB_Has(TB_AFTER));
        T_ASSERT(ed.doc.count == 1 && ed.doc.history[0].kind == CMD_RESIZE && Ed_Dirty());
        T_ASSERT(W3_CameraFits(ed.doc.w3i, ed.doc.w3e));
        T_EQ(TE_Changed(tb.copy), TB_STRIP);
        for (uint32_t y = tb_strip[1]; y <= tb_strip[3]; y++)
            for (uint32_t x = tb_strip[0]; x <= tb_strip[2]; x++) T_ASSERT(TB_Only(x, y, false));
        T_ASSERT(TB_Edged(tb_strip, false) && TB_Edged(tb_kept, true));
        TB_Send("ed_undo");
        break;
    case 5: /* undone: the map as it opened, which saves as it was read */
        T_ASSERT(TB_Has("\"ok\":true") && TB_AsOpened() && !Ed_Dirty());
        TE_RemoveSaved(TB_UNDONE);
        TB_Send("ed_saveas " TB_UNDONE "\ned_bounds");
        break;
    case 6:
        T_ASSERT(TB_Has("\"ok\":true") && TB_Has("bounds size=64x32 margins=6,4,4,4 ") && TB_Has("history=0/1"));
        T_ASSERT(TE_SameAs(TB_UNDONE, TB_MAP));
        TE_RemoveSaved(TB_SAVED);
        TB_Send("ed_redo\ned_saveas " TB_SAVED);
        break;
    case 7: /* the game reads the margins, the bounds and the map edge */
        T_ASSERT(TB_Has("\"ok\":true") && !Ed_Dirty());
        TB_ReadSaved();
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_bounds, ed_bounds_opens_a_margin_with_its_map_edge_as_one_edit_and_refuses_what_the_size_page_does) {
    FOR_LOOP(e, sizeof(tb_editions) / sizeof(*tb_editions)) {
        memset(&tb, 0, sizeof(tb));
        Cvar_Set("fs_expansion", tb_editions[e]);
        TE_Begin(TB_Step);
        snprintf(tb.bridge, sizeof(tb.bridge), "%s/ai-bounds-%u", te.home, e);
        Cvar_Set("ed_bridge", tb.bridge);
        TE_Run(TB_MAP);
        T_EQ(te.stage, 8u);
        TE_RemoveSaved(TB_SAVED), TE_RemoveSaved(TB_UNDONE);
        free(tb.copy), free(tb.cells);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
