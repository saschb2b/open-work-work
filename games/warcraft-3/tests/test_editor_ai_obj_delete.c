/*
 * test_editor_ai_obj_delete.c - ed_obj_delete (games/warcraft-3/editor/ed_ai_obj.c, docs/editor/ai-obj-delete.md)
 * through the live bridge's mailbox (client/cl_editor_bridge.c), each request between ed_begin and ed_end as
 * tools/oww.py editor sends it: a custom item an AI request made by mistake taken out as the Object Editor's Delete
 * takes the selected one, one undoable edit; the map saved without it and read back through the game's codecs; undo
 * brings it back, redo takes it again. Refused: a standard object, an id the kind does not hold, a word that is no
 * kind. Before it the bridge could make custom objects (ed_obj_new) but not remove one, so a mistake stayed in the
 * saved map. On the pathing maps (test_editor_units.c's fixture) in both editions.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_objects.h"

#define TOD_BUF 16384 // bytes; response.json read buffer, as test_editor_ai.c's
#define TOD_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)
#define TOD_ITEM MAKEFOURCC('I', '0', 'D', 'L') /* the custom item the test makes and deletes */
#define TOD_UNIT MAKEFOURCC('h', 'D', 'L', '0') /* the custom unit made beside it, which stays */

static struct { cstring_t expansion, map, saved; } const tod_editions[] = {
    { "0", TE_PATHING, "Maps\\AI\\ObjDelete.w3m" },
    { "1", TE_PATHING_TFT, "Maps\\AI\\ObjDelete.w3x" },
};

static struct {
    uint32_t edition, sent, done; /* the running edition; requests sent; the history's length as the map opened */
    bool waiting;
    char bridge[TOD_PATH], resp[TOD_BUF];
} tod;

/* A request into the mailbox as tools/oww_editor.py writes it: with batch its commands between ed_begin and ed_end
 * (the default), without as --no-batch sends them; written to request.cmd.tmp and renamed to request.cmd. */
static void TOD_Send(cstring_t cmds, bool batch) {
    char tmp[TOD_PATH + 32], dst[TOD_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tod.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tod.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, batch ? "// id:r%u\ned_begin\n%s\ned_end\n" : "// id:r%u\n%s\n", ++tod.sent, cmds);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tod.waiting = true, te.stage++;
}

/* response.json into tod.resp: whether it answers the last request. */
static bool TOD_Answered(void) {
    char path[TOD_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tod.bridge);
    snprintf(id, sizeof(id), "\"id\":\"r%u\"", tod.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tod.resp, 1, sizeof(tod.resp) - 1, f);
    fclose(f);
    tod.resp[n] = '\0';
    return strstr(tod.resp, id) != NULL;
}

static bool TOD_Has(cstring_t text) { return strstr(tod.resp, text) != NULL; }

/* Whether a map's object file holds the custom object id. */
static bool TOD_Holds(w3MapDoc_t *doc, cstring_t file, uint32_t id) {
    w3MapFile_t const *f = W3Map_Find(doc, file);
    return f && f->data && W3_ObjRecord(f->data, id);
}

/* Whether the saved map, read back through the game's codecs, holds the custom object id in file. */
static bool TOD_Saved(cstring_t file, uint32_t id) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tod_editions[tod.edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    bool const open = saved && W3Map_Open(&doc, saved, size, err, sizeof(err));
    bool held = false;
    T_ASSERT(open);
    if (open) W3Map_Decode(&doc), held = TOD_Holds(&doc, file, id), W3Map_Free(&doc);
    free(saved);
    return held;
}

static void TOD_StepMake(void) {
    char cmds[256];
    switch (te.stage) {
    case 0: /* an item and a unit made in one request: one step of the history */
        tod.done = ed.doc.done;
        TOD_Send("ed_obj_new item iXpm \"AI Crown\" I0DL\ned_obj_new unit hXft \"AI Footman\" hDL0", true);
        break;
    case 1:
        T_ASSERT(TOD_Has("\"ok\":true") && TOD_Has("created obj I0DL kind=item"));
        T_ASSERT(TOD_Has("created obj hDL0 kind=unit"));
        T_EQ(ed.doc.done, tod.done + 1);
        T_ASSERT(TOD_Holds(&ed.doc.map, "war3map.w3t", TOD_ITEM) && TOD_Holds(&ed.doc.map, "war3map.w3u", TOD_UNIT));
        snprintf(cmds, sizeof(cmds), "ed_saveas %s", tod_editions[tod.edition].saved);
        TOD_Send(cmds, true);
        break;
    case 2: /* the saved map holds both: the reader finds what the next save leaves out */
        T_ASSERT(TOD_Has("\"ok\":true") && TOD_Has("saved "));
        T_ASSERT(TOD_Saved("war3map.w3t", TOD_ITEM) && TOD_Saved("war3map.w3u", TOD_UNIT));
        TOD_Send("ed_obj_delete item I0DL\ned_obj_list item custom\ned_obj_list unit custom", true);
        break;
    case 3: /* the item gone from the tab's list and the map's file, the unit kept; one edit */
        T_ASSERT(TOD_Has("\"ok\":true") && TOD_Has("deleted obj I0DL kind=item"));
        T_ASSERT(!TOD_Has("obj I0DL base=") && TOD_Has("obj_list item shown="));
        T_ASSERT(TOD_Has("obj hDL0 base=hXft custom=1"));
        T_EQ(ed.doc.done, tod.done + 2);
        T_ASSERT(!TOD_Holds(&ed.doc.map, "war3map.w3t", TOD_ITEM) && TOD_Holds(&ed.doc.map, "war3map.w3u", TOD_UNIT));
        snprintf(cmds, sizeof(cmds), "ed_saveas %s", tod_editions[tod.edition].saved);
        TOD_Send(cmds, true);
        break;
    }
}

static void TOD_StepCheck(void) {
    switch (te.stage) {
    case 4: /* saved without it */
        T_ASSERT(TOD_Has("\"ok\":true") && !Ed_Dirty());
        T_ASSERT(!TOD_Saved("war3map.w3t", TOD_ITEM) && TOD_Saved("war3map.w3u", TOD_UNIT));
        TOD_Send("ed_obj_delete unit hXft\ned_obj_delete item hDL0\ned_obj_delete unit Q999\n"
                 "ed_obj_delete thing hDL0\ned_obj_delete item", true);
        break;
    case 5: /* refused, each with its reason, and nothing changed */
        T_ASSERT(TOD_Has("\"ok\":false") && TOD_Has("hXft is a standard object"));
        T_ASSERT(TOD_Has("object hDL0 not found in item") && TOD_Has("object Q999 not found in unit"));
        T_ASSERT(TOD_Has("usage: ed_obj_delete"));
        T_EQ(ed.doc.done, tod.done + 2);
        T_ASSERT(TOD_Holds(&ed.doc.map, "war3map.w3u", TOD_UNIT) && !Ed_Dirty());
        TOD_Send("ed_undo 1\ned_obj_list item custom", true);
        break;
    case 6: /* undone: the item back */
        T_ASSERT(TOD_Has("\"ok\":true") && TOD_Has("undone 1") && TOD_Has("obj I0DL base=iXpm custom=1"));
        T_ASSERT(TOD_Holds(&ed.doc.map, "war3map.w3t", TOD_ITEM) && Ed_Dirty());
        /* TODO: sent without ed_begin, as --no-batch does: between ed_begin and ed_end the batch is open, Ed_CanRedo
         * refuses while it is, and ed_redo replies "redone 0" (ed_ai.c's Ed_UndoRedo never reaches Ed_Redo, which
         * would close the batch first). A fix of its own, outside ed_obj_delete. */
        TOD_Send("ed_redo 1\ned_obj_list item custom", false);
        break;
    case 7: /* redone: gone again, the map as saved, so it closes without asking */
        T_ASSERT(TOD_Has("\"ok\":true") && TOD_Has("redone 1") && !TOD_Has("obj I0DL base="));
        T_ASSERT(!TOD_Holds(&ed.doc.map, "war3map.w3t", TOD_ITEM) && !Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

static void TOD_Step(void) {
    if (!ed.doc.open || (tod.waiting && !TOD_Answered())) return;
    tod.waiting = false;
    if (te.stage <= 3) TOD_StepMake();
    else TOD_StepCheck();
}

TEST(editor_ai_obj_delete, ed_obj_delete_takes_a_custom_object_out_undoably_and_refuses_a_standard_one) {
    FOR_LOOP(e, sizeof(tod_editions) / sizeof(*tod_editions)) {
        memset(&tod, 0, sizeof(tod));
        tod.edition = e;
        Cvar_Set("fs_expansion", tod_editions[e].expansion);
        TE_Begin(TOD_Step);
        snprintf(tod.bridge, sizeof(tod.bridge), "%s/ai-objdel-%u", te.home, e);
        Cvar_Set("ed_bridge", tod.bridge);
        TE_RemoveSaved(tod_editions[e].saved);
        TE_Run(tod_editions[e].map);
        T_EQ(te.stage, 8u);
        TE_RemoveSaved(tod_editions[e].saved);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
