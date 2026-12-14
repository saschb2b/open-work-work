/*
 * test_editor_agent_outliner.c - the Outliner's "Last AI request" filter (docs/editor/outliner.md,
 * docs/editor/agent-panel.md): its AI pill lists only the records the newest AI request whose edits stand touched and
 * that are still on the map, each once, named in the line over the list. Before any request it lists none and says so;
 * a request that moves a record the map had lists that record alone; one taken back by its card's Revert gives the list
 * back to the request before it. Requests go through the bridge's real mailbox as test_editor_agent.c sends them, on
 * the pathing maps in both editions.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_outliner.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TAO_BUF 16384 // bytes; response.json read buffer, as test_editor_agent.c's
#define TAO_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)

static struct { cstring_t expansion, map; } const tao_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t sent, done, doodads; /* requests sent; the history and the doodads as opened */
    bool waiting;
    char bridge[TAO_PATH], resp[TAO_BUF];
} tao;

static void TAO_Send(cstring_t text) {
    char tmp[TAO_PATH + 32], dst[TAO_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tao.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tao.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:o%u\n%s\n", ++tao.sent, text);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tao.waiting = true, te.stage++;
}

static bool TAO_Answered(void) {
    char path[TAO_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tao.bridge);
    snprintf(id, sizeof(id), "\"id\":\"o%u\"", tao.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tao.resp, 1, sizeof(tao.resp) - 1, f);
    fclose(f);
    tao.resp[n] = '\0';
    return strstr(tao.resp, id) != NULL;
}

static uint32_t TAO_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

/* Whether the list's rows are exactly these doodads, in any order. */
static bool TAO_Rows(uint32_t n, int32_t const *want) {
    edPick_t p;
    if (Ed_OutlinerCount() != n) return false;
    FOR_LOOP(i, n) {
        bool found = false;
        FOR_LOOP(k, n) found = found || (Ed_OutlinerRow(k, &p) && p.layer == LAYER_DOODADS && p.index == want[i]);
        if (!found) return false;
    }
    return true;
}

/* The first text of this frame drawn exactly as label (TE_Find gives the last): the newest card's. */
static teText_t const *TAO_First(cstring_t label) {
    FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, label)) return &te.texts[i];
    return NULL;
}

static void TAO_Step(void) {
    dooDoodad_t const hand = { .id = MAKEFOURCC('X', 'N', 'o', 'n'), .pos = { 256, 256, 0 }, .scale = { 1, 1, 1 },
                               .flags = 2, .life = 100 };
    char cmds[256];
    if (!ed.doc.open) return;
    if (tao.waiting && !TAO_Answered()) return;
    tao.waiting = false;
    switch (te.stage) {
    case 0:
        Ed_WorkspaceDock()->bottom_h = EDP_DOCK_MAX_H; /* the drawer dragged tall: every card button in view */
        Ed_WorkspaceActivatePanel("wc3.agent");
        tao.done = ed.doc.done, tao.doodads = TAO_Doodads();
        T_ASSERT(TE_Click(ED_OUT_AI_PILL));
        te.stage++, te.wait = 1;
        break;
    case 1: /* no AI request yet: no rows, and the line over the list says why */
        T_EQ(Ed_OutlinerCount(), 0u);
        T_ASSERT(TE_Drawn(ED_OUT_AI_NONE));
        snprintf(cmds, sizeof(cmds), "ed_begin \"Two trees\"\ned_doodad XNon 128 128\ned_doodad XNon -128 128\n"
                 "ed_move_obj doodads %u 0 0\ned_end", tao.doodads); /* placed, then one moved: still each record once */
        TAO_Send(cmds);
        break;
    case 2:
        T_ASSERT(strstr(tao.resp, "\"ok\":true") != NULL);
        T_ASSERT(Ed_Place(LAYER_DOODADS, &hand)); /* a hand placement after it: the user's, not in the list */
        te.stage++, te.wait = 1;
        break;
    case 3: {
        int32_t const two[2] = { (int32_t)tao.doodads, (int32_t)tao.doodads + 1 };
        T_ASSERT(TAO_Rows(2, two));
        T_ASSERT(TE_Drawn("Last AI request: Two trees"));
        TAO_Send("ed_info"); /* a request that only reads leaves no card, and the list as it was */
        break;
    }
    case 4:
        TAO_Send("ed_begin \"Nudge\"\ned_move_obj doodads 0 64 64\ned_end");
        break;
    case 5:
        te.stage++, te.wait = 1;
        break;
    case 6: {
        int32_t const first = 0;
        T_ASSERT(TAO_Rows(1, &first));
        T_ASSERT(TE_Drawn("Last AI request: Nudge"));
        T_EQ(ed.doc.done, tao.done + 3); /* Two trees, the hand placement, Nudge on top */
        te.stage++;
        break;
    }
    case 7: { /* Revert on the newest card, Nudge's: the list goes back to the request before it */
        teText_t const *t = TAO_First("Revert");
        T_ASSERT(t != NULL);
        if (t) TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true;
        te.stage++, te.wait = 2;
        break;
    }
    case 8: {
        T_EQ(ed.doc.done, tao.done + 2); /* Nudge taken back; Two trees and the hand placement stand */
        int32_t const two[2] = { (int32_t)tao.doodads, (int32_t)tao.doodads + 1 };
        T_ASSERT(TAO_Rows(2, two));
        T_ASSERT(TE_Drawn("Last AI request: Two trees"));
        Ed_OutlinerSetQuery("zzzz"); /* the search still filters it */
        te.stage++, te.wait = 1;
        break;
    }
    case 9:
        T_EQ(Ed_OutlinerCount(), 0u);
        Ed_OutlinerSetQuery(""), Ed_OutlinerSetFilter(-1);
        while (ed.doc.done > tao.done) Ed_Undo(); /* the map as opened, so it closes without asking to save */
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_agent_outliner, the_last_ai_request_filter_lists_what_it_touched) {
    FOR_LOOP(e, sizeof(tao_editions) / sizeof(*tao_editions)) {
        memset(&tao, 0, sizeof(tao));
        Cvar_Set("fs_expansion", tao_editions[e].expansion);
        TE_Begin(TAO_Step);
        snprintf(tao.bridge, sizeof(tao.bridge), "%s/agent-outliner-%u", te.home, e);
        Cvar_Set("ed_bridge", tao.bridge);
        TE_Run(tao_editions[e].map);
        T_EQ(te.stage, 10u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
