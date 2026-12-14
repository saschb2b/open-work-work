/*
 * test_editor_agent_history.c - a request that stops half way, and the History panel (docs/editor/agent-panel.md,
 * docs/editor/history-panel.md). Requests go through the bridge's real mailbox as test_editor_agent.c sends them. A
 * named request of 3 edits is one undo step named after it; a hand edit after it keeps World Editor's name and is the
 * user's; a request that fails after 2 edits and never sends ed_end is marked failed, and its 2 edits are one undo
 * step the moment it ends, which its card's Revert takes back alone. Before, its batch stayed open after the request:
 * Revert was greyed and the next hand edit had to close it. The History tab lists every step newest first with an AI
 * or You badge, says which are undone, and a click on a row undoes or redoes to it. On the pathing maps in both
 * editions.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_agent.h"
#include "games/warcraft-3/editor/ed_batch.h"
#include "games/warcraft-3/editor/ed_group.h"
#include "games/warcraft-3/editor/ed_history.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TAH_BUF 16384 // bytes; response.json read buffer, as test_editor_agent.c's
#define TAH_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)
#define TAH_NAME 160  // bytes; the hand edit's name as the Edit menu shows it

static struct { cstring_t expansion, map; } const tah_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t sent, done, doodads; /* requests sent; the history and the doodads as opened */
    bool waiting;
    char bridge[TAH_PATH], resp[TAH_BUF], hand[TAH_NAME];
} tah;

static void TAH_Send(cstring_t text) {
    char tmp[TAH_PATH + 32], dst[TAH_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tah.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tah.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:h%u\n%s\n", ++tah.sent, text);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tah.waiting = true, te.stage++;
}

static bool TAH_Answered(void) {
    char path[TAH_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tah.bridge);
    snprintf(id, sizeof(id), "\"id\":\"h%u\"", tah.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tah.resp, 1, sizeof(tah.resp) - 1, f);
    fclose(f);
    tah.resp[n] = '\0';
    return strstr(tah.resp, id) != NULL;
}

static bool TAH_Has(cstring_t text) { return strstr(tah.resp, text) != NULL; }
static uint32_t TAH_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }
/* The edits the step Undo takes back holds: a group's, else 0 (no group to read, where the batch is still open). */
static uint32_t TAH_GroupSize(void) {
    edCmd_t const *cmd = Ed_UndoCmd();
    return cmd && cmd->kind == CMD_GROUP ? ARRAY_COUNT(cmd->rec.group->cmds) : 0;
}

/* The first text of this frame drawn exactly as label (TE_Find gives the last): the newest card's. */
static teText_t const *TAH_First(cstring_t label) {
    FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, label)) return &te.texts[i];
    return NULL;
}

static bool TAH_Grey(teText_t const *t) {
    struct nk_color const g = Edp_Theme()->text_disabled;
    return t && t->color.r == g.r && t->color.g == g.g && t->color.b == g.b;
}

static bool TAH_Click(teText_t const *t) {
    if (!t) return false;
    TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2);
    te.release = true;
    return true;
}

/* How many texts of this frame in the bottom dock, the History panel's, are exactly label: the Outliner's filter pill
 * in the left dock says "AI" too. */
static uint32_t TAH_Count(cstring_t label) {
    struct nk_rect const b = Ed_WorkspaceDock()->rects.bottom;
    uint32_t n = 0;
    FOR_LOOP(i, te.num_texts) n += !strcmp(te.texts[i].text, label) && te.texts[i].rect.x >= b.x && te.texts[i].rect.y >= b.y;
    return n;
}

static void TAH_Step(void) {
    if (!ed.doc.open) return;
    if (tah.waiting && !TAH_Answered()) return;
    tah.waiting = false;
    switch (te.stage) {
    case 0:
        Ed_WorkspaceDock()->bottom_h = EDP_DOCK_MAX_H; /* the drawer dragged tall: every row of the test in view */
        tah.done = ed.doc.done, tah.doodads = TAH_Doodads();
        TAH_Send("ed_begin \"Shop area\"\ned_doodad XNon 128 128\ned_doodad XNon -128 128\n"
                 "ed_terrain circle 0 0 128 raise 64\ned_end");
        break;
    case 1: /* a labelled request of 3 edits: one undo step with its label; then a hand edit, named as before */
        T_ASSERT(TAH_Has("\"ok\":true"));
        T_EQ(ed.doc.done, tah.done + 1);
        T_ASSERT(Ed_UndoCmd()->kind == CMD_GROUP && Ed_UndoCmd()->req);
        T_EQ(TAH_GroupSize(), 3u);
        T_STREQ(Ed_CmdText(Ed_UndoCmd()), "AI: Shop area (3 edits)");
        Ed_Delete(LAYER_DOODADS, 0);
        T_EQ(ed.doc.done, tah.done + 2);
        T_ASSERT(Ed_UndoCmd()->kind != CMD_GROUP && !Ed_UndoCmd()->req);
        snprintf(tah.hand, sizeof(tah.hand), "%s", Ed_CmdText(Ed_UndoCmd()));
        T_ASSERT(strncmp(tah.hand, ED_BATCH_AI, strlen(ED_BATCH_AI)) != 0);
        /* a request that fails after 2 edits and never sends ed_end */
        TAH_Send("ed_begin \"Gold mine\"\ned_doodad XNon 256 256\ned_doodad XNon -256 256\ned_list bogus");
        break;
    case 2: /* failed, and its 2 edits already one step: its batch ended with it */
        T_ASSERT(TAH_Has("\"ok\":false"));
        T_ASSERT(!Ed_BatchOpen());
        T_EQ(ed.doc.done, tah.done + 3);
        T_ASSERT(Ed_UndoCmd()->kind == CMD_GROUP && Ed_UndoCmd()->req);
        T_EQ(TAH_GroupSize(), 2u);
        T_EQ(TAH_Doodads(), tah.doodads + 3);
        te.stage++, te.wait = 1; /* the panel as drawn after the request ended */
        break;
    case 3:
        T_ASSERT(TE_Drawn("Gold mine") && TE_Drawn("1 error") && TE_Drawn("+2 doodads"));
        T_ASSERT(TAH_First("Revert") && !TAH_Grey(TAH_First("Revert"))); /* the newest card's, drawn first */
        T_ASSERT(TAH_Click(TAH_First("Revert")));
        te.stage++;
        break;
    case 4: /* Revert took back exactly the failed request's 2 doodads; the hand edit is on top again */
        T_EQ(TAH_Doodads(), tah.doodads + 1);
        T_EQ(ed.doc.done, tah.done + 2);
        T_ASSERT(!Ed_UndoCmd()->req);
        T_NOT_NULL(Edp_PanelFind(Ed_WorkspaceDock(), "wc3.history"));
        Ed_WorkspaceActivatePanel("wc3.history");
        te.stage++, te.wait = 1;
        break;
    case 5: /* the History tab: every step newest first with its badge, the undone one marked so, not by color alone */
        T_ASSERT(TE_Drawn("Gold mine (2 edits)") && TE_Drawn("Shop area (3 edits)") && TE_Drawn(tah.hand));
        T_ASSERT(!TE_Drawn("AI: Shop area"));
        T_EQ(TAH_Count("AI"), 2u);
        T_EQ(TAH_Count("You"), 1u);
        T_ASSERT(TE_Drawn("undone") && TE_Drawn("Start of history"));
        T_ASSERT(TE_Find("Gold mine (2 edits)")->rect.y < TE_Find("Shop area (3 edits)")->rect.y);
        /* one row a step: a blank row under each (nk_spacing in a row's last cell) put them two rows apart */
        T_ASSERT(TE_Find(tah.hand)->rect.y - TE_Find("Gold mine (2 edits)")->rect.y < 2 * ED_HISTORY_ROW);
        T_ASSERT(TE_Click("Start of history"));
        te.stage++;
        break;
    case 6: /* back to the map as opened; a click on the first request redoes up to it */
        T_EQ(ed.doc.done, tah.done);
        T_EQ(TAH_Doodads(), tah.doodads);
        T_ASSERT(TE_Click("Shop area (3 edits)"));
        te.stage++;
        break;
    case 7:
        T_EQ(ed.doc.done, tah.done + 1);
        T_EQ(TAH_Doodads(), tah.doodads + 2);
        Ed_Undo(); /* the map as opened, so it closes without asking to save */
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_agent_history, a_failed_request_is_one_step_and_the_history_panel_jumps) {
    FOR_LOOP(e, sizeof(tah_editions) / sizeof(*tah_editions)) {
        memset(&tah, 0, sizeof(tah));
        Cvar_Set("fs_expansion", tah_editions[e].expansion);
        TE_Begin(TAH_Step);
        snprintf(tah.bridge, sizeof(tah.bridge), "%s/agent-history-%u", te.home, e);
        Cvar_Set("ed_bridge", tah.bridge);
        TE_Run(tah_editions[e].map);
        T_EQ(te.stage, 8u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
