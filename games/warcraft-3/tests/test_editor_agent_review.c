/*
 * test_editor_agent_review.c - Ask before applying (docs/editor/agent-review.md): with the Agent panel's "Ask first"
 * on, a bridge request that edits is held after its last command. Its edits stand on the map, outlined, and its card
 * offers Accept and Reject; the host writes an interim answer marked pending and reads no next request until the user
 * decides. A hand edit while it waits is the user's and greys Reject until it is undone; Reject takes the request's
 * edits back and answers ok:false, Accept keeps them and answers ok:true. Requests go through the bridge's real
 * mailbox as test_editor_agent.c sends them, on the pathing maps in both editions.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_agent.h"
#include "games/warcraft-3/editor/ed_agent_review.h"
#include "games/warcraft-3/editor/ed_batch.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TAR_BUF 16384 // bytes; response.json read buffer, as test_editor_agent.c's
#define TAR_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)
#define TAR_SHOP "ed_begin \"Shop area\"\ned_doodad XNon 128 128\ned_doodad XNon -128 128\ned_end"

static struct { cstring_t expansion, map; } const tar_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t sent, done, doodads; /* requests sent; the history and the doodads as opened */
    bool waiting, final;          /* waiting for an answer; for the final one, not the interim pending one */
    char bridge[TAR_PATH], resp[TAR_BUF];
} tar;

static void TAR_Send(cstring_t text) {
    char tmp[TAR_PATH + 32], dst[TAR_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tar.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tar.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:r%u\n%s\n", ++tar.sent, text);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tar.waiting = true, tar.final = false, te.stage++;
}

/* The answer to the last request is in response.json: any (the interim one too), or only the final one. */
static bool TAR_Answered(void) {
    char path[TAR_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tar.bridge);
    snprintf(id, sizeof(id), "\"id\":\"r%u\"", tar.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tar.resp, 1, sizeof(tar.resp) - 1, f);
    fclose(f);
    tar.resp[n] = '\0';
    return strstr(tar.resp, id) && (!tar.final || !strstr(tar.resp, "\"pending\""));
}

static bool TAR_Has(cstring_t text) { return strstr(tar.resp, text) != NULL; }
static uint32_t TAR_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

static bool TAR_Grey(cstring_t label) {
    teText_t const *t = TE_Find(label);
    struct nk_color const g = Edp_Theme()->text_disabled;
    return t && t->color.r == g.r && t->color.g == g.g && t->color.b == g.b;
}

/* A button clicked, then the final answer waited for. */
static void TAR_Decide(cstring_t label) {
    T_ASSERT(TE_Click(label));
    tar.waiting = tar.final = true, te.stage++;
}

static void TAR_Step(void) {
    if (!ed.doc.open) return;
    if (tar.waiting && !TAR_Answered()) return;
    tar.waiting = false;
    switch (te.stage) {
    case 0:
        Ed_WorkspaceDock()->bottom_h = EDP_DOCK_MAX_H; /* the drawer dragged tall: every row of the test in view */
        Ed_WorkspaceActivatePanel("wc3.agent");
        tar.done = ed.doc.done, tar.doodads = TAR_Doodads();
        te.stage++, te.wait = 1;
        break;
    case 1:
        T_ASSERT(!Ed_AgentAsking());
        T_ASSERT(TE_Click(ED_REVIEW_TOGGLE));
        te.stage++, te.wait = 1;
        break;
    case 2:
        T_ASSERT(Ed_AgentAsking());
        TAR_Send(TAR_SHOP);
        break;
    case 3: /* held: its edits stand and are outlined, the interim answer says pending, the card asks */
        T_ASSERT(TAR_Has("\"pending\":\"review\""));
        T_EQ(TAR_Doodads(), tar.doodads + 2);
        T_ASSERT(!Ed_BatchOpen());
        T_EQ(ed.doc.done, tar.done + 1);
        te.stage++, te.wait = 1;
        break;
    case 4:
        T_ASSERT(TE_Drawn("Review") && TE_Drawn("Shop area") && TE_Drawn("+2 doodads"));
        T_ASSERT(TE_Drawn("Accept") && TE_Drawn("Reject") && !TE_Drawn("Revert"));
        T_ASSERT(TE_Drawn(ED_REVIEW_PILL));
        T_EQ(Ed_AgentReviewOutlines(), 2u);
        T_ASSERT(!TAR_Grey("Reject"));
        Ed_Delete(LAYER_DOODADS, 0); /* a hand edit while it waits: the user's, on top of the request's */
        T_ASSERT(!Ed_UndoCmd()->req);
        te.stage++, te.wait = 1;
        break;
    case 5: /* Reject greys under the user's edit and comes back once it is undone */
        T_ASSERT(TAR_Grey("Reject"));
        Ed_Undo();
        te.stage++, te.wait = 1;
        break;
    case 6:
        T_ASSERT(!TAR_Grey("Reject"));
        TAR_Decide("Reject");
        break;
    case 7: /* rejected: its edits taken back, the answer ok:false says so, and the card says Rejected */
        T_ASSERT(TAR_Has("\"ok\":false") && TAR_Has("rejected"));
        T_EQ(TAR_Doodads(), tar.doodads);
        T_EQ(ed.doc.done, tar.done);
        TAR_Send(TAR_SHOP);
        break;
    case 8:
        T_ASSERT(TAR_Has("\"pending\":\"review\""));
        te.stage++, te.wait = 1;
        break;
    case 9:
        T_ASSERT(TE_Drawn("Rejected"));
        TAR_Decide("Accept");
        break;
    case 10: /* accepted: its edits stay, the answer ok:true, the card Kept with no Revert */
        T_ASSERT(TAR_Has("\"ok\":true") && TAR_Has("accepted"));
        T_EQ(TAR_Doodads(), tar.doodads + 2);
        T_EQ(Ed_AgentReviewOutlines(), 0u);
        te.stage++, te.wait = 1;
        break;
    case 11:
        T_ASSERT(TE_Drawn("Kept") && !TE_Drawn("Revert") && !TE_Drawn(ED_REVIEW_PILL));
        T_ASSERT(TE_Click(ED_REVIEW_TOGGLE)); /* off again: the next request answers at once */
        te.stage++, te.wait = 1;
        break;
    case 12:
        T_ASSERT(!Ed_AgentAsking());
        TAR_Send("ed_doodad XNon 256 256");
        break;
    case 13:
        T_ASSERT(TAR_Has("\"ok\":true") && !TAR_Has("\"pending\""));
        while (ed.doc.done > tar.done) Ed_Undo(); /* the map as opened, so it closes without asking to save */
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_agent_review, ask_first_holds_a_request_until_accept_or_reject) {
    FOR_LOOP(e, sizeof(tar_editions) / sizeof(*tar_editions)) {
        memset(&tar, 0, sizeof(tar));
        Cvar_Set("fs_expansion", tar_editions[e].expansion);
        Cvar_Set("ed_agent_ask", "0");
        TE_Begin(TAR_Step);
        snprintf(tar.bridge, sizeof(tar.bridge), "%s/agent-review-%u", te.home, e);
        Cvar_Set("ed_bridge", tar.bridge);
        TE_Run(tar_editions[e].map);
        T_EQ(te.stage, 14u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("ed_agent_ask", "0");
    Cvar_Set("fs_expansion", "0");
}
