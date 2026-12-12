/*
 * test_editor_agent_context.c - ed_context and the Agent panel's Pin selection (games/warcraft-3/editor/ed_context.c,
 * docs/editor/agent-panel.md), through the live bridge's mailbox: the AI learns which doodads the user selected, by
 * creation number, and where the user looks; pinned, the selection stays what ed_context says after the user selected
 * something else, until Unpin. Before, the user had no way to point at things for the AI but typing coordinates or
 * creation numbers into a chat. On the pathing maps in both editions.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_changes.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TX_BUF 16384 // bytes; response.json read buffer, as test_editor_ai.c's
#define TX_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)

static struct { cstring_t expansion, map; } const tx_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static struct {
    uint32_t sent;
    bool waiting;
    char want[64]; /* the doodads= the two selected doodads make */
    char bridge[TX_PATH], resp[TX_BUF];
} tx;

static void TX_Send(cstring_t text) {
    char tmp[TX_PATH + 32], dst[TX_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tx.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tx.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:x%u\n%s\n", ++tx.sent, text);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tx.waiting = true, te.stage++;
}

static bool TX_Answered(void) {
    char path[TX_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tx.bridge);
    snprintf(id, sizeof(id), "\"id\":\"x%u\"", tx.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tx.resp, 1, sizeof(tx.resp) - 1, f);
    fclose(f);
    tx.resp[n] = '\0';
    return strstr(tx.resp, id) != NULL;
}

static bool TX_Has(cstring_t text) { return strstr(tx.resp, text) != NULL; }

static uint32_t TX_Ref(uint32_t index) {
    return Ed_RecRef(LAYER_DOODADS, Ed_List(LAYER_DOODADS)->recs + index * ed_places[LAYER_DOODADS].size);
}

static void TX_Step(void) {
    if (!ed.doc.open || (tx.waiting && !TX_Answered())) return;
    tx.waiting = false;
    switch (te.stage) {
    case 0: /* the user selects two doodads and looks at a point */
        Ed_SelNone();
        Ed_SelAdd((edPick_t){ LAYER_DOODADS, 0 }), Ed_SelAdd((edPick_t){ LAYER_DOODADS, 1 });
        ed.cam.pos = (vec2_t){ 192, -64 };
        snprintf(tx.want, sizeof(tx.want), "doodads=#%u,#%u", TX_Ref(0), TX_Ref(1));
        TX_Send("ed_context");
        break;
    case 1:
        T_ASSERT(TX_Has("\"ok\":true") && TX_Has("context pinned=0 point=192,-64") && TX_Has(tx.want));
        T_ASSERT(!TX_Has("units="));
        Ed_WorkspaceActivatePanel("wc3.agent");
        te.stage++, te.wait = 1;
        break;
    case 2:
        T_ASSERT(TE_Click("Pin selection"));
        te.stage++;
        break;
    case 3: /* pinned: the user's next selection and view leave it as it was */
        T_ASSERT(TE_Drawn("pinned for ed_context: 2 doodads around 192,-64") && TE_Find("Unpin"));
        Ed_SelNone();
        ed.cam.pos = (vec2_t){ 0, 0 };
        TX_Send("ed_context");
        break;
    case 4:
        T_ASSERT(TX_Has("context pinned=1 point=192,-64") && TX_Has(tx.want));
        T_ASSERT(TE_Click("Unpin"));
        te.stage++;
        break;
    case 5:
        TX_Send("ed_context");
        break;
    case 6: /* unpinned: nothing is selected now; requests that only read leave no card, only their count */
        T_ASSERT(TX_Has("context pinned=0 point=0,0") && !TX_Has("doodads="));
        T_ASSERT(TE_Drawn("AI requests: 0, 3 only read") && !TE_Drawn("ed_context"));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_agent_context, ed_context_tells_the_selection_and_pin_keeps_it) {
    FOR_LOOP(e, sizeof(tx_editions) / sizeof(*tx_editions)) {
        memset(&tx, 0, sizeof(tx));
        Cvar_Set("fs_expansion", tx_editions[e].expansion);
        TE_Begin(TX_Step);
        snprintf(tx.bridge, sizeof(tx.bridge), "%s/context-%u", te.home, e);
        Cvar_Set("ed_bridge", tx.bridge);
        TE_Run(tx_editions[e].map);
        T_EQ(te.stage, 7u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
