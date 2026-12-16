/* A whole bridge request normally runs in one frame. Follow agent must show the ground before painting it,
 * then travel to the next placement while both edits still belong to one undo step. */
#include "test_editor.h"
#include "games/warcraft-3/editor/ed_agent.h"
#include <stdio.h>
#include <string.h>

/* The camera and document as seen after each real editor frame in the two editions. */
static struct {
    char dir[512];
    uint32_t done, rev, count;
    float zoom;
    bool sweeping, arrived, between;
} taf;

/* The editor reads this mailbox on its next frame, after the test has closed the file. */
static void TAF_Send(cstring_t text) {
    char path[sizeof(taf.dir) + 32];
    snprintf(path, sizeof(path), "%s/request.cmd", taf.dir);
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:follow%u\n%s\n", te.stage, text);
    fclose(f);
    te.stage++;
}

static void TAF_Step(void) {
    if (!ed.doc.open) return;
    switch (te.stage) {
    case 0:
        taf.done = ed.doc.done, taf.rev = Ed_Rev(), taf.count = ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs);
        ed.cam.pos = (vec2_t){ -384, 0 };
        taf.zoom = ed.cam.dist;
        TAF_Send("ed_terrain circle 0 0 64 raise 8");
        break;
    case 1:
        if (Ed_AgentRunningReq()) break;
        T_EQ(ed.cam.pos.x, -384);
        T_EQ(Ed_Rev(), taf.rev + 1);
        T_ASSERT(TE_Click("Follow agent"));
        te.stage++, te.wait = 2;
        break;
    case 2:
        TAF_Send("ed_begin \"Road\"\ned_terrain rect 128 -128 384 128 raise 16\ned_doodad XNon -256 128\ned_end");
        break;
    case 3:
        if (Ed_AgentRunningReq()) {
            if (Ed_Rev() == taf.rev + 1) {
                taf.sweeping |= ed.cam.pos.x > -384 && ed.cam.pos.x < 256;
                taf.arrived |= ed.cam.pos.x == 256;
            }
            if (Ed_Rev() == taf.rev + 2 && ed.cam.pos.x < 256) taf.between = true;
            break;
        }
        T_ASSERT(taf.sweeping && taf.arrived && taf.between);
        T_EQ(ed.cam.pos.x, -256);
        T_EQ(ed.cam.pos.y, 128);
        T_EQ(ed.cam.dist, taf.zoom);
        T_EQ(Ed_Rev(), taf.rev + 3);
        T_EQ(ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs), taf.count + 1);
        T_EQ(ed.doc.done, taf.done + 2);
        Ed_Undo();
        T_EQ(ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs), taf.count);
        T_ASSERT(TE_Click("Follow agent"));
        te.stage++, te.wait = 2;
        break;
    case 4:
        TAF_Send("ed_doodad XNon 128 128");
        break;
    case 5:
        if (Ed_AgentRunningReq()) break;
        T_EQ(ed.cam.pos.x, -256);
        T_ASSERT(TE_Click("Follow agent"));
        te.stage++, te.wait = 2;
        break;
    case 6:
        TAF_Send("ed_begin \"Take over\"\ned_doodad XNon 384 0\ned_doodad XNon -384 128\ned_end");
        break;
    case 7: /* A manual pan during a flight releases the camera for both placements. */
        T_ASSERT(Ed_AgentRunningReq());
        ed.cam.pos = (vec2_t){ 0, -256 };
        te.stage++;
        break;
    case 8:
        if (Ed_AgentRunningReq()) break;
        T_EQ(ed.cam.pos.x, 0);
        T_EQ(ed.cam.pos.y, -256);
        T_EQ(ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs), taf.count + 3);
        TAF_Send("ed_begin \"Thin the grove\"\ned_delete_obj doodads 0\ned_doodad XNon 384 0\ned_end");
        break;
    case 9: /* A real undo while the index is pending makes that request stale. */
        T_ASSERT(Ed_AgentRunningReq());
        TE_Key(SDLK_z, KMOD_LCTRL);
        te.stage++;
        break;
    case 10:
        if (Ed_AgentRunningReq()) break;
        T_EQ(ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs), taf.count + 1);
        T_EQ(ed.doc.done, taf.done + 2);
        T_ASSERT(TE_Drawn("map changed during Follow agent"));
        while (ed.doc.done > taf.done) Ed_Undo();
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_agent_follow, an_opt_in_pan_precedes_each_edit_in_one_undo_step) {
    FOR_LOOP(e, 2) {
        memset(&taf, 0, sizeof(taf));
        TE_Begin(TAF_Step);
        snprintf(taf.dir, sizeof(taf.dir), "%s/follow-%u", te.home, e);
        Cvar_Set("ed_bridge", taf.dir);
        Cvar_Set("ed_agent_follow", "0");
        Cvar_Set("fs_expansion", e ? "1" : "0");
        TE_Run(e ? TE_PATHING_TFT : TE_PATHING);
        T_EQ(te.stage, 11u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("ed_agent_follow", "0");
    Cvar_Set("fs_expansion", "0");
}
