/*
 * test_editor_ai.c - live AI bridge (client/cl_editor_bridge.c) and high-level map-building commands
 * (games/warcraft-3/editor/ed_ai*.c, docs/editor/ai-bridge.md): drives the real CL_EditorRun loop with ed_bridge
 * pointing to a scratch directory, exchanges atomic request.cmd / response.json messages across frames, and checks
 * inspection, terrain sculpting, object placement/modification, Object Editor edits, custom triggers, validation,
 * undo/redo and saving in both Reign of Chaos and The Frozen Throne.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TAI_BUF 16384 // bytes; response.json read buffer for test assertions
#define TAI_PATH 512  // bytes; bridge directory + filename buffer (avoids -Wformat-truncation on PATHSTR)

static struct {
    uint32_t edition;
    char bridge[TAI_PATH], code_file[TAI_PATH];
    char resp[TAI_BUF];
    char custom_id[8];
    uint32_t req_seq;
    bool waiting;
    uint32_t stage_ok;
} tai;

static struct { cstring_t expansion, map, trig_map, saved, unit_id, dood_id; } const tai_editions[] = {
    { "0", TE_PATHING, "Maps\\Launch-generated.w3m", "Maps\\AI\\Built.w3m", "hXft", "XNon" },
    { "1", TE_PATHING_TFT, "Maps\\Launch-generated.w3x", "Maps\\AI\\Built.w3x", "hXft", "XNon" },
};

static bool TAI_ReadResp(cstring_t expected_id) {
    char p[TAI_PATH + 32];
    snprintf(p, sizeof(p), "%s/response.json", tai.bridge);
    FILE *f = fopen(p, "rb");
    if (!f) return false;
    size_t const n = fread(tai.resp, 1, sizeof(tai.resp) - 1, f);
    fclose(f);
    tai.resp[n] = '\0';
    char needle[96];
    snprintf(needle, sizeof(needle), "\"id\":\"%s\"", expected_id);
    return strstr(tai.resp, needle) != NULL;
}

static void TAI_Send(cstring_t id, cstring_t cmds) {
    char tmp[TAI_PATH + 32], dst[TAI_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tai.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tai.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:%s\n%s\n", id, cmds);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tai.waiting = true;
}

static void TAI_WriteCode(cstring_t text) {
    FILE *f = fopen(tai.code_file, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fwrite(text, 1, strlen(text), f);
    fclose(f);
}

/* Parse "created obj XXXX" from tai.resp into tai.custom_id. */
static bool TAI_ParseCreatedObj(void) {
    cstring_t const p = strstr(tai.resp, "created obj ");
    if (!p || strlen(p + 12) < 4) return false;
    memcpy(tai.custom_id, p + 12, 4), tai.custom_id[4] = '\0';
    return true;
}

/* Stages 0-5: discovery, inspection, terrain sculpting, undo/redo, placement and editing. */
static void TAI_StepWorld(void) {
    char cmds[1024];
    switch (te.stage) {
    case 0: {
        char sess[TAI_PATH + 32];
        struct stat st;
        if (!ed.doc.open) return;
        snprintf(sess, sizeof(sess), "%s/session.json", tai.bridge);
        T_EQ(stat(sess, &st), 0);
        tai.req_seq = ++te.stage;
        TAI_Send("s1", "ed_info\ned_state\ned_list units\ned_terrain_query -256 -256 256 256 2");
        break;
    }
    case 1:
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "info map=") != NULL);
        T_ASSERT(strstr(tai.resp, "tiles ") != NULL);
        T_ASSERT(strstr(tai.resp, "terrain_query ") != NULL);
        T_ASSERT(strstr(tai.resp, "vertex ") != NULL);
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        TAI_Send("s2", "ed_terrain circle 0 0 192 tile 1\n"
                       "ed_terrain rect -128 -128 128 128 blight\n"
                       "ed_terrain circle 0 0 192 raise 64\n"
                       "ed_terrain rect -128 -128 0 0 cliff 3\n"
                       "ed_terrain circle 256 256 128 water shallow");
        break;
    case 2:
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "terrain changed=") != NULL);
        T_ASSERT(Ed_Dirty());
        T_ASSERT(ed.doc.done >= 4);
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        TAI_Send("s3", "ed_undo 2\ned_redo 1");
        break;
    case 3:
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "undone 2") != NULL);
        T_ASSERT(strstr(tai.resp, "redone 1") != NULL);
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        snprintf(cmds, sizeof(cmds),
                 "ed_spawn %s 0 128 128 90\n"
                 "ed_doodad %s -128 128 45 1.2 0\n"
                 "ed_region Arena -256 -256 256 256\n"
                 "ed_cam_add IntroCam 0 0 1800 304 90\n"
                 "ed_list regions\ned_list cameras",
                 tai_editions[tai.edition].unit_id, tai_editions[tai.edition].dood_id);
        TAI_Send("s4", cmds);
        break;
    case 4: {
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "spawned unit ") != NULL);
        T_ASSERT(strstr(tai.resp, "placed doodad ") != NULL);
        T_ASSERT(strstr(tai.resp, "created region ") != NULL);
        T_ASSERT(strstr(tai.resp, "name=\\\"Arena\\\"") != NULL);
        T_ASSERT(strstr(tai.resp, "created camera ") != NULL);
        T_ASSERT(strstr(tai.resp, "name=\\\"IntroCam\\\"") != NULL);
        uint32_t const uidx = ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs) - 1;
        uint32_t const didx = ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs) - 1;
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        snprintf(cmds, sizeof(cmds),
                 "ed_unit_prop %u hp 75\n"
                 "ed_move_obj units %u 256 128\n"
                 "ed_delete_obj doodads %u\n"
                 "ed_undo 1", uidx, uidx, didx);
        TAI_Send("s5", cmds);
        break;
    }
    case 5: {
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "hp=75") != NULL);
        T_ASSERT(strstr(tai.resp, "moved units ") != NULL);
        T_ASSERT(strstr(tai.resp, "deleted doodads ") != NULL);
        uint32_t const uidx = ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs) - 1;
        dooUnit_t const *u = &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[uidx];
        T_EQ(u->life, 75);
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        TAI_Send("s6", "ed_obj_list unit all\ned_obj_new unit hXft \"AI Paladin\"");
        break;
    }
    }
}

/* Stages 6-10: Object Editor edits, triggers, JASS validation, save and error reporting. */
static void TAI_StepObjects(void) {
    char cmds[1024];
    switch (te.stage) {
    case 6:
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(TAI_ParseCreatedObj());
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        snprintf(cmds, sizeof(cmds),
                 "ed_obj_set unit %s uhpm 900\n"
                 "ed_obj_get unit %s uhpm\n"
                 "ed_obj_reset unit %s uhpm",
                 tai.custom_id, tai.custom_id, tai.custom_id);
        TAI_Send("s7", cmds);
        break;
    case 7:
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "value=\\\"900\\\"") != NULL);
        T_ASSERT(strstr(tai.resp, "modified=1") != NULL);
        T_ASSERT(strstr(tai.resp, "reset ") != NULL);
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        TAI_WriteCode("function InitTrig_AIHello takes nothing returns nothing\nendfunction\n");
        snprintf(cmds, sizeof(cmds),
                 "ed_open %s\n"
                 "ed_trig_list\n"
                 "ed_trig_new AIHello 0 1",
                 tai_editions[tai.edition].trig_map);
        TAI_Send("s8", cmds);
        break;
    case 8: {
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "created trigger ") != NULL);
        int tidx = 0;
        cstring_t const p = strstr(tai.resp, "created trigger ");
        if (p) tidx = atoi(p + 16);
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        snprintf(cmds, sizeof(cmds),
                 "ed_trig_code %d \"%s\"\n"
                 "ed_validate\n"
                 "ed_saveas %s",
                 tidx, tai.code_file, tai_editions[tai.edition].saved);
        TAI_Send("s9", cmds);
        break;
    }
    case 9:
        T_ASSERT(strstr(tai.resp, "\"ok\":true") != NULL);
        T_ASSERT(strstr(tai.resp, "code=") != NULL);
        T_ASSERT(strstr(tai.resp, "validate ok") != NULL);
        T_ASSERT(strstr(tai.resp, "saved ") != NULL);
        T_ASSERT(!Ed_Dirty());
        tai.stage_ok++;
        tai.req_seq = ++te.stage;
        TAI_Send("s10", "ed_spawn ZZZZ 0 0 0");
        break;
    case 10:
        T_ASSERT(strstr(tai.resp, "\"ok\":false") != NULL);
        T_ASSERT(strstr(tai.resp, "error:") != NULL);
        tai.stage_ok++;
        TE_Close();
        break;
    }
}

static void TAI_Step(void) {
    char id[32];
    snprintf(id, sizeof(id), "s%u", tai.req_seq);
    if (tai.waiting) {
        if (!TAI_ReadResp(id)) return;
        tai.waiting = false;
    }
    if (te.stage <= 5) TAI_StepWorld();
    else TAI_StepObjects();
}

TEST(editor_ai, bridge_and_commands_build_and_save_maps_in_both_editions) {
    FOR_LOOP(e, sizeof(tai_editions) / sizeof(*tai_editions)) {
        memset(&tai, 0, sizeof(tai));
        tai.edition = e;
        Cvar_Set("fs_expansion", tai_editions[e].expansion);
        TE_Begin(TAI_Step);
        snprintf(tai.bridge, sizeof(tai.bridge), "%s/ai-bridge-%u", te.home, e);
        snprintf(tai.code_file, sizeof(tai.code_file), "%s/ai-trig-%u.j", te.home, e);
        Cvar_Set("ed_bridge", tai.bridge);
        TE_Run(tai_editions[e].map);
        T_EQ(tai.stage_ok, 10u);
        /* Verify session.json was cleaned up on shutdown. */
        char sess[TAI_PATH + 32];
        struct stat st;
        snprintf(sess, sizeof(sess), "%s/session.json", tai.bridge);
        T_ASSERT(stat(sess, &st) != 0);
        /* Verify the saved map reads back as a valid archive. */
        uint32_t sz = 0;
        uint8_t *bytes = TE_ReadSaved(tai_editions[e].saved, &sz);
        T_NOT_NULL(bytes);
        T_ASSERT(sz > 0);
        free(bytes);
        Cvar_Set("ed_bridge", "");
    }
}
