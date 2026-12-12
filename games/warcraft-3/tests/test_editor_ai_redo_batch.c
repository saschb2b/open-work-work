/*
 * test_editor_ai_redo_batch.c - ed_redo in a request between ed_begin and ed_end (games/warcraft-3/editor/ed_ai.c,
 * docs/editor/ai-batch.md), through the live bridge's mailbox (client/cl_editor_bridge.c) as tools/oww.py editor and
 * the MCP tool send every request: a placement undone, then redone by a request of its own, is back and the history
 * moved; a request whose edit comes before its ed_redo ends the redo branch, as an edit does. Before the fix ed_redo
 * replied "redone 0" in every wrapped request: Ed_CanRedo refuses while a batch is open, and the batch ed_begin opened
 * was still open. On the pathing maps in both editions.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_batch.h"

#define TRB_BUF 16384 // bytes; response.json read buffer, as test_editor_ai.c's
#define TRB_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)

static struct { cstring_t expansion, map, doodad; } const trb_editions[] = {
    { "0", TE_PATHING, "XNon" },
    { "1", TE_PATHING_TFT, "XNon" },
};

static struct {
    uint32_t edition, sent, done, doodads; /* the running edition; requests sent; the history and doodads as opened */
    bool waiting;
    char bridge[TRB_PATH], resp[TRB_BUF];
} trb;

/* A request into the mailbox as tools/oww_editor.py's batched() writes it: its commands between ed_begin and ed_end,
 * written to request.cmd.tmp and renamed to request.cmd. */
static void TRB_Send(cstring_t cmds) {
    char tmp[TRB_PATH + 32], dst[TRB_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", trb.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", trb.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:r%u\ned_begin\n%s\ned_end\n", ++trb.sent, cmds);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    trb.waiting = true, te.stage++;
}

/* response.json into trb.resp: whether it answers the last request. */
static bool TRB_Answered(void) {
    char path[TRB_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", trb.bridge);
    snprintf(id, sizeof(id), "\"id\":\"r%u\"", trb.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(trb.resp, 1, sizeof(trb.resp) - 1, f);
    fclose(f);
    trb.resp[n] = '\0';
    return strstr(trb.resp, id) != NULL;
}

static bool TRB_Has(cstring_t text) { return strstr(trb.resp, text) != NULL; }
static uint32_t TRB_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

static void TRB_Step(void) {
    char cmds[128], want[64];
    cstring_t const id = trb_editions[trb.edition].doodad;
    if (!ed.doc.open || (trb.waiting && !TRB_Answered())) return;
    trb.waiting = false;
    switch (te.stage) {
    case 0: /* a placement */
        trb.done = ed.doc.done, trb.doodads = TRB_Doodads();
        snprintf(cmds, sizeof(cmds), "ed_doodad %s 128 128", id);
        TRB_Send(cmds);
        break;
    case 1:
        T_ASSERT(TRB_Has("\"ok\":true") && TRB_Has("placed doodad "));
        T_EQ(TRB_Doodads(), trb.doodads + 1);
        T_EQ(ed.doc.done, trb.done + 1);
        TRB_Send("ed_undo");
        break;
    case 2: /* undone: the redo branch holds it */
        T_ASSERT(TRB_Has("\"ok\":true") && TRB_Has("undone 1"));
        T_EQ(TRB_Doodads(), trb.doodads);
        T_EQ(ed.doc.done, trb.done);
        T_EQ(ed.doc.count, trb.done + 1);
        TRB_Send("ed_redo");
        break;
    case 3: /* redone by a request of its own: back, the history one further, no batch left open */
        snprintf(want, sizeof(want), "redone 1 history=%u/%u", trb.done + 1, trb.done + 1);
        T_ASSERT(TRB_Has("\"ok\":true") && TRB_Has(want));
        T_EQ(TRB_Doodads(), trb.doodads + 1);
        T_EQ(ed.doc.done, trb.done + 1);
        T_ASSERT(!Ed_BatchOpen());
        TRB_Send("ed_undo");
        break;
    case 4: /* an edit before ed_redo in one request joins the history first and ends the redo branch */
        T_EQ(TRB_Doodads(), trb.doodads);
        snprintf(cmds, sizeof(cmds), "ed_doodad %s -128 128\ned_redo", id);
        TRB_Send(cmds);
        break;
    case 5:
        snprintf(want, sizeof(want), "redone 0 history=%u/%u", trb.done + 1, trb.done + 1);
        T_ASSERT(TRB_Has("\"ok\":true") && TRB_Has(want));
        T_EQ(TRB_Doodads(), trb.doodads + 1); /* the new doodad only: the undone one stays undone */
        TRB_Send("ed_undo");
        break;
    case 6: /* the map as opened, so it closes without asking to save */
        T_EQ(TRB_Doodads(), trb.doodads);
        T_EQ(ed.doc.done, trb.done);
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_redo_batch, ed_redo_between_ed_begin_and_ed_end_redoes) {
    FOR_LOOP(e, sizeof(trb_editions) / sizeof(*trb_editions)) {
        memset(&trb, 0, sizeof(trb));
        trb.edition = e;
        Cvar_Set("fs_expansion", trb_editions[e].expansion);
        TE_Begin(TRB_Step);
        snprintf(trb.bridge, sizeof(trb.bridge), "%s/ai-redo-%u", te.home, e);
        Cvar_Set("ed_bridge", trb.bridge);
        TE_Run(trb_editions[e].map);
        T_EQ(te.stage, 7u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
