/*
 * test_editor_agent.c - the Agent panel (games/warcraft-3/editor/ed_agent.c, docs/editor/agent-panel.md): the user
 * watches, reviews and steers what an AI does through the live bridge (client/cl_editor_bridge.c). Requests go through
 * the real mailbox as tools/oww_editor.py writes them. A named request (ed_begin "Shop area") shows as a card that
 * says it works while it runs, with the status bar's "AI working" pill; done, its chips count what it touched, the
 * Edit menu offers "Undo AI: Shop area (3 edits)", Show selects and frames its doodads, Revert takes it back only
 * while it is the edit on top, and Keep accepts it. ed_undo from the bridge refuses the user's own edit without force.
 * Before, the user saw nothing of a request but its edits, and its undo was named after its first edit. On the
 * pathing maps in both editions.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_agent.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TA_BUF 16384 // bytes; response.json read buffer, as test_editor_ai.c's
#define TA_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)

static struct { cstring_t expansion, map; } const ta_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t edition, sent, done, doodads; /* the running edition; requests sent; the history and doodads as opened */
    bool waiting, working;                 /* a request is out; its card and the pill were seen while it ran */
    char bridge[TA_PATH], resp[TA_BUF];
} ta;

/* A request into the mailbox: its id line, then its text as it is (the test writes ed_begin and ed_end itself). */
static void TA_Send(cstring_t text) {
    char tmp[TA_PATH + 32], dst[TA_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", ta.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", ta.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:r%u\n%s\n", ++ta.sent, text);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    ta.waiting = true, te.stage++;
}

static bool TA_Answered(void) {
    char path[TA_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", ta.bridge);
    snprintf(id, sizeof(id), "\"id\":\"r%u\"", ta.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(ta.resp, 1, sizeof(ta.resp) - 1, f);
    fclose(f);
    ta.resp[n] = '\0';
    return strstr(ta.resp, id) != NULL;
}

static bool TA_Has(cstring_t text) { return strstr(ta.resp, text) != NULL; }
static uint32_t TA_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

/* The nth (from 0, in drawing order: the newest card first) text drawn exactly as label, NULL past the last. */
static teText_t const *TA_Nth(cstring_t label, uint32_t nth) {
    FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, label) && !nth--) return &te.texts[i];
    return NULL;
}

static bool TA_GreyText(teText_t const *t) {
    struct nk_color const g = Edp_Theme()->text_disabled;
    return t && t->color.r == g.r && t->color.g == g.g && t->color.b == g.b;
}

static bool TA_ClickNth(cstring_t label, uint32_t nth) {
    teText_t const *t = TA_Nth(label, nth);
    if (!t) return false;
    TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2);
    te.release = true;
    return true;
}

/* While a request runs: its card says so and the status bar's pill is up. */
static void TA_Watch(void) {
    if (te.stage == 1 && TE_Drawn("AI working") && TE_Drawn("Shop area") && TE_Drawn("Working")) ta.working = true;
}

static void TA_Step(void) {
    if (!ed.doc.open) return;
    if (ta.waiting && !TA_Answered()) return TA_Watch();
    ta.waiting = false;
    switch (te.stage) {
    case 0: /* the panel is there before any request, behind the Console; the request waits a few frames to be seen */
        T_NOT_NULL(Edp_PanelFind(Ed_WorkspaceDock(), "wc3.agent"));
        T_ASSERT(!Edp_PanelIsActive(Ed_WorkspaceDock(), "wc3.agent"));
        Ed_WorkspaceDock()->bottom_h = EDP_DOCK_MAX_H; /* the drawer dragged tall: every card of the test in view */
        ta.done = ed.doc.done, ta.doodads = TA_Doodads();
        TA_Send("ed_begin \"Shop area\"\ned_doodad XNon 128 128\ned_doodad XNon -128 128\n"
                "ed_terrain circle 0 0 128 raise 64\nwait 4\ned_end");
        break;
    case 1: /* one edit named after the request, a card with its chips, the Agent tab brought to the front once */
        T_ASSERT(TA_Has("\"ok\":true") && TA_Has("batch end edits=3"));
        T_ASSERT(ta.working);
        T_EQ(ed.doc.done, ta.done + 1);
        T_EQ(TA_Doodads(), ta.doodads + 2);
        T_ASSERT(Ed_UndoCmd()->kind == CMD_GROUP && Ed_UndoCmd()->req);
        T_ASSERT(Edp_PanelIsActive(Ed_WorkspaceDock(), "wc3.agent"));
        T_ASSERT(TE_Drawn("Shop area") && TE_Drawn("Done") && TE_Drawn("+2 doodads") && TE_Drawn("terrain"));
        T_ASSERT(!TE_Drawn("AI working"));
        T_ASSERT(TA_Nth("Revert", 0) && !TA_GreyText(TA_Nth("Revert", 0)));
        T_ASSERT(TE_Click(Ed_Text(S_MENU_EDIT)));
        te.stage++;
        break;
    case 2: /* the Edit menu names the request, not its first edit */
        T_ASSERT(TE_Drawn("AI: Shop area (3 edits)"));
        T_ASSERT(TE_Click(Ed_Text(S_MENU_EDIT)));
        te.stage++;
        break;
    case 3:
        T_ASSERT(!TE_Drawn("AI: Shop area (3 edits)"));
        ed.cam.pos = (vec2_t){ 400, -400 }; /* away from what the request touched */
        T_ASSERT(TE_Click("Show"));
        te.stage++;
        break;
    case 4: { /* Show: the request's two doodads selected, and the view on what it touched (the doodads at y 128, the
               * terrain around the middle) */
        edList_t const *list = Ed_List(LAYER_DOODADS);
        T_EQ(Ed_SelCount(), 2u);
        T_ASSERT(Ed_Selected(LAYER_DOODADS, ARRAY_COUNT(list->recs) - 1) && Ed_Selected(LAYER_DOODADS, ARRAY_COUNT(list->recs) - 2));
        T_ASSERT(fabsf(ed.cam.pos.x) < 1.0f && ed.cam.pos.y > -128.0f && ed.cam.pos.y <= 128.0f);
        TA_Send("ed_begin\ned_doodad XNon 256 -256\ned_end"); /* a request with no name */
        break;
    }
    case 5: { /* named after its command; the first request's Revert greyed under it */
        T_ASSERT(TA_Has("\"ok\":true"));
        T_ASSERT(TE_Drawn("ed_doodad XNon 256 -256") && TE_Drawn("+1 doodad"));
        T_ASSERT(TA_Nth("Revert", 1) && !TA_GreyText(TA_Nth("Revert", 0)) && TA_GreyText(TA_Nth("Revert", 1)));
        /* the user's own edit on top greys both; taken back by the user, the second request is on top again */
        Ed_Delete(LAYER_DOODADS, 0);
        te.stage++, te.wait = 1;
        break;
    }
    case 6:
        T_ASSERT(TA_GreyText(TA_Nth("Revert", 0)) && TA_GreyText(TA_Nth("Revert", 1)));
        Ed_Undo();
        te.stage++, te.wait = 1;
        break;
    case 7: /* Revert on the second request takes back its doodad, and the first is on top again */
        T_ASSERT(!TA_GreyText(TA_Nth("Revert", 0)) && TA_GreyText(TA_Nth("Revert", 1)));
        T_ASSERT(TA_ClickNth("Revert", 0));
        te.stage++;
        break;
    case 8: /* Restore puts it back */
        T_EQ(TA_Doodads(), ta.doodads + 2);
        T_EQ(ed.doc.done, ta.done + 1);
        T_ASSERT(TE_Drawn("Reverted"));
        T_ASSERT(TA_Nth("Revert", 0) && !TA_GreyText(TA_Nth("Revert", 0)) && !TA_Nth("Revert", 1));
        T_ASSERT(TE_Find("Restore") && !TE_Grey("Restore"));
        T_ASSERT(TE_Click("Restore"));
        te.stage++;
        break;
    case 9: /* and Revert takes it back again */
        T_EQ(TA_Doodads(), ta.doodads + 3);
        T_EQ(ed.doc.done, ta.done + 2);
        T_ASSERT(!TE_Find("Restore") && !TA_GreyText(TA_Nth("Revert", 0)));
        T_ASSERT(TA_ClickNth("Revert", 0));
        te.stage++;
        break;
    case 10: /* the user's edit on top ends the redo history, so Restore greys; the AI's ed_undo leaves it alone */
        T_EQ(TA_Doodads(), ta.doodads + 2);
        Ed_Delete(LAYER_DOODADS, 0);
        TA_Send("ed_begin\ned_undo\ned_end");
        break;
    case 11:
        T_ASSERT(TA_Has("\"ok\":false") && TA_Has("the user's"));
        T_EQ(TA_Doodads(), ta.doodads + 1);
        T_EQ(ed.doc.done, ta.done + 2);
        T_ASSERT(TE_Drawn("1 error") && TE_Grey("Restore"));
        TA_Send("ed_begin\ned_undo force\ned_end");
        break;
    case 12: /* with force it takes the user's edit back; Keep accepts the first request, which then offers no Revert */
        T_ASSERT(TA_Has("\"ok\":true") && TA_Has("undone 1"));
        T_EQ(TA_Doodads(), ta.doodads + 2);
        T_ASSERT(TE_Click("Keep"));
        te.stage++;
        break;
    case 13:
        T_ASSERT(TE_Drawn("Kept") && !TA_Nth("Revert", 0));
        Ed_Undo(); /* the map as opened, so it closes without asking to save */
        T_EQ(TA_Doodads(), ta.doodads);
        T_EQ(ed.doc.done, ta.done);
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_agent, the_agent_panel_shows_names_reverts_and_keeps_ai_requests) {
    FOR_LOOP(e, sizeof(ta_editions) / sizeof(*ta_editions)) {
        memset(&ta, 0, sizeof(ta));
        ta.edition = e;
        Cvar_Set("fs_expansion", ta_editions[e].expansion);
        TE_Begin(TA_Step);
        snprintf(ta.bridge, sizeof(ta.bridge), "%s/agent-%u", te.home, e);
        Cvar_Set("ed_bridge", ta.bridge);
        TE_Run(ta_editions[e].map);
        T_EQ(te.stage, 14u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
