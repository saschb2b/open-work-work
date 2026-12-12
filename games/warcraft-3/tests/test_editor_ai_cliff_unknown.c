/*
 * test_editor_ai_cliff_unknown.c - ed_terrain's optional cliff type of cliff <layer> [cliff4cc] and
 * water <shallow|deep|dry> [cliff4cc] (games/warcraft-3/editor/ed_ai_terrain.c, docs/editor/ai-bridge.md), through
 * the live bridge's mailbox (client/cl_editor_bridge.c): a cliff type the map's tileset lacks is an error that changes
 * nothing and pushes no undo entry, as clifftype refuses it. Both ops ran on and replied success, the vertices keeping
 * their old cliff type. A type the tileset lists still applies. On the pathing maps in both editions: cliff types CLdi
 * and CLgr, every vertex of type 0 on layer 2 but (2, 6), a layer up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

#define TCU_BUF 16384 // bytes; response.json read buffer, as test_editor_ai.c's
#define TCU_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)
#define TCU_RECT "rect -384 128 -128 384" /* vertices x 1-3 by y 5-7: layer 2 and (2, 6) on layer 3, all dry */
#define TCU_ERROR "error: ed_terrain: cliff CYdi is not in this map's tileset" /* Cityscape's dirt cliff */

static struct { cstring_t expansion, map; } const tcu_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t sent, done; /* requests sent; history as the map opened */
    bool waiting;
    uint8_t *copy; /* the vertices as the map opened */
    char bridge[TCU_PATH], resp[TCU_BUF];
} tcu;

/* A request into the mailbox as tools/oww_editor.py writes it: request.cmd.tmp renamed to request.cmd. */
static void TCU_Send(cstring_t cmds) {
    char tmp[TCU_PATH + 32], dst[TCU_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tcu.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tcu.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:c%u\n%s\n", ++tcu.sent, cmds);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tcu.waiting = true, te.stage++;
}

/* response.json into tcu.resp: whether it answers the last request. */
static bool TCU_Answered(void) {
    char path[TCU_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tcu.bridge);
    snprintf(id, sizeof(id), "\"id\":\"c%u\"", tcu.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tcu.resp, 1, sizeof(tcu.resp) - 1, f);
    fclose(f);
    tcu.resp[n] = '\0';
    return strstr(tcu.resp, id) != NULL;
}

static bool TCU_Has(cstring_t text) { return strstr(tcu.resp, text) != NULL; }

/* The last request was refused: an error reply, no vertex changed and no undo entry. */
static void TCU_Refused(void) {
    T_ASSERT(TCU_Has("\"ok\":false") && TCU_Has(TCU_ERROR));
    T_ASSERT(!TCU_Has("terrain changed="));
    T_EQ(TE_Changed(tcu.copy), 0u);
    T_EQ(ed.doc.done, tcu.done);
}

static void TCU_Step(void) {
    if (!ed.doc.open || (tcu.waiting && !TCU_Answered())) return;
    tcu.waiting = false;
    switch (te.stage) {
    case 0: /* mixed layers in the shape, all of cliff type 0 */
        tcu.copy = TE_Copy();
        T_NOT_NULL(tcu.copy);
        T_EQ(Ed_Vertex(2, 6).level, 3u);
        T_EQ(Ed_Vertex(1, 5).level, 2u);
        T_EQ(Ed_Vertex(1, 5).cliff, 0u);
        tcu.done = ed.doc.done;
        TCU_Send("ed_terrain " TCU_RECT " cliff 3 CYdi");
        break;
    case 1:
        TCU_Refused();
        TCU_Send("ed_terrain " TCU_RECT " water shallow CYdi");
        break;
    case 2:
        TCU_Refused();
        TCU_Send("ed_terrain " TCU_RECT " cliff 3 CLgr"); /* a type the tileset lists still applies */
        break;
    case 3:
        T_ASSERT(TCU_Has("\"ok\":true") && TCU_Has("terrain changed="));
        T_EQ(Ed_Vertex(1, 5).level, 3u);
        T_EQ(Ed_Vertex(1, 5).cliff, 1u);
        T_EQ(ed.doc.done, tcu.done + 1);
        TCU_Send("ed_undo");
        break;
    case 4: /* the map as it opened, so it closes without asking to save */
        T_ASSERT(TCU_Has("\"ok\":true") && TCU_Has("undone 1"));
        T_EQ(TE_Changed(tcu.copy), 0u);
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_cliff_unknown, cliff_and_water_refuse_a_cliff_type_the_tileset_lacks) {
    FOR_LOOP(e, sizeof(tcu_editions) / sizeof(*tcu_editions)) {
        memset(&tcu, 0, sizeof(tcu));
        Cvar_Set("fs_expansion", tcu_editions[e].expansion);
        TE_Begin(TCU_Step);
        snprintf(tcu.bridge, sizeof(tcu.bridge), "%s/ai-cliff-unknown-%u", te.home, e);
        Cvar_Set("ed_bridge", tcu.bridge);
        TE_Run(tcu_editions[e].map);
        T_EQ(te.stage, 5u);
        free(tcu.copy);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
