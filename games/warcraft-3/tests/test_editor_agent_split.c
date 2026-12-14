/*
 * test_editor_agent_split.c - a hand edit while an AI request runs (docs/editor/agent-panel.md#who-made-an-edit): the
 * request's scripted input (ed_key, ed_click, ed_stroke) is the request's, a key the user presses during its wait is
 * the user's. The user's edit splits the request's open batch: what the request did before it is one undo step, the
 * user's edit one of its own (req 0, "by=user"), and what the request does after it a second step under the same label.
 * Before, the host's scripted events came as SDL's as a hand's did, so the user's edit joined the AI's batch, and
 * Ctrl+Z or the card's Revert took it back with the AI's. Requests go through the bridge's real mailbox, the user's key
 * through SDL's own queue, on the pathing maps in both editions.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_batch.h"
#include "games/warcraft-3/editor/ed_group.h"
#include "games/warcraft-3/editor/ed_history.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TAS_BUF 16384 // bytes; response.json read buffer, as test_editor_agent.c's
#define TAS_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)

static struct { cstring_t expansion, map; } const tas_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t sent, done, doodads; /* requests sent; the history and the doodads as opened */
    bool waiting, pressed;        /* waiting for the answer; the user's Delete pressed during the request's wait */
    char bridge[TAS_PATH], resp[TAS_BUF];
} tas;

static void TAS_Send(cstring_t text) {
    char tmp[TAS_PATH + 32], dst[TAS_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tas.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tas.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:s%u\n%s\n", ++tas.sent, text);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tas.waiting = true, te.stage++;
}

static bool TAS_Answered(void) {
    char path[TAS_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tas.bridge);
    snprintf(id, sizeof(id), "\"id\":\"s%u\"", tas.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tas.resp, 1, sizeof(tas.resp) - 1, f);
    fclose(f);
    tas.resp[n] = '\0';
    return strstr(tas.resp, id) != NULL;
}

static uint32_t TAS_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }
static edCmd_t const *TAS_Entry(uint32_t back) { return &ed.doc.history[ed.doc.done - back]; }
static uint32_t TAS_Edits(edCmd_t const *c) { return c->kind == CMD_GROUP ? ARRAY_COUNT(c->rec.group->cmds) : 1; }

/* While the request waits: once its first doodad is placed (after its scripted Delete), the user selects a doodad and
 * presses Delete, once. */
static void TAS_Hand(void) {
    if (tas.pressed || te.stage != 1 || TAS_Doodads() != tas.doodads) return;
    Ed_SelNone(), Ed_SelAdd((edPick_t){ LAYER_DOODADS, 0 });
    TE_Key(SDLK_DELETE, 0);
    tas.pressed = true;
}

static void TAS_Step(void) {
    if (!ed.doc.open) return;
    if (tas.waiting && !TAS_Answered()) return TAS_Hand();
    tas.waiting = false;
    switch (te.stage) {
    case 0:
        tas.done = ed.doc.done, tas.doodads = TAS_Doodads();
        Ed_SelNone(), Ed_SelAdd((edPick_t){ LAYER_DOODADS, 0 }); /* what the request's scripted Delete deletes */
        TAS_Send("ed_begin \"Shop area\"\ned_key delete\ned_doodad XNon 128 128\nwait 8\n"
                 "ed_doodad XNon -128 128\ned_end");
        break;
    case 1: /* the request's two steps around the user's own: the scripted Delete is the request's, the pressed one not */
        T_ASSERT(strstr(tas.resp, "\"ok\":true") != NULL);
        T_ASSERT(tas.pressed);
        T_ASSERT(!Ed_BatchOpen());
        T_EQ(TAS_Doodads(), tas.doodads); /* -1 +1 by the request, -1 by the user, +1 by the request */
        T_EQ(ed.doc.done, tas.done + 3);
        if (ed.doc.done != tas.done + 3) {
            while (ed.doc.done > tas.done) Ed_Undo(); /* closes without asking to save, so the run ends */
            return (void)(TE_Close(), te.stage = 99);
        }
        T_ASSERT(TAS_Entry(3)->req && TAS_Entry(3)->kind == CMD_GROUP && TAS_Edits(TAS_Entry(3)) == 2);
        T_STREQ(Ed_CmdText(TAS_Entry(3)), "AI: Shop area (2 edits)");
        T_ASSERT(!TAS_Entry(2)->req && TAS_Entry(2)->kind == CMD_DELETE);
        T_ASSERT(TAS_Entry(1)->req == TAS_Entry(3)->req && TAS_Edits(TAS_Entry(1)) == 1);
        T_STREQ(Ed_CmdText(TAS_Entry(1)), "AI: Shop area (1 edit)");
        TAS_Send("ed_changes 0");
        break;
    case 2: /* ed_changes tells the user's edit from the AI's */
        T_ASSERT(strstr(tas.resp, "by=user") != NULL && strstr(tas.resp, "by=ai") != NULL);
        while (ed.doc.done > tas.done) Ed_Undo(); /* the map as opened, so it closes without asking to save */
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_agent_split, a_hand_edit_while_a_request_runs_splits_its_batch) {
    FOR_LOOP(e, sizeof(tas_editions) / sizeof(*tas_editions)) {
        memset(&tas, 0, sizeof(tas));
        Cvar_Set("fs_expansion", tas_editions[e].expansion);
        TE_Begin(TAS_Step);
        snprintf(tas.bridge, sizeof(tas.bridge), "%s/agent-split-%u", te.home, e);
        Cvar_Set("ed_bridge", tas.bridge);
        TE_Run(tas_editions[e].map);
        T_EQ(te.stage, 3u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
