/*
 * ed_doc.c - the map document: opening a map through the map-file codecs (w3_mapdoc.c), saving it, and every edit as a
 * command in a history that undo and redo walk. A save with no file changed writes the archive back byte for byte;
 * otherwise W3Map_Save packs a new one (docs/editor.md).
 */
#include "ed_doodad.h"
#include "ed_height.h"
#include "ed_props.h"
#include "ed_resize.h"
#include "ed_misc.h"
#include "ed_object.h"
#include "ed_unit.h"
#include "ed_minimap.h"
#include "ed_models.h"
#include "ed_mapscript.h"
#include "ed_melee.h"
#include "ed_filecmd.h"
#include "ed_import.h"
#include "ed_sound.h"
#include "ed_group.h"
#include "ed_testmap.h"
#include "ed_batch.h"
#include "ed_changes.h"
#include "ed_select.h"
#include "ed_clip.h"
#include "ed_backup.h"
#include "ed_orig.h"
#include "ed_recent.h"
#include "ed_tabs.h"
#include "ed_console.h"
#include "ed_trigcheck.h"
#include "ed_agent.h"
#include "ed_assets.h"
#include <stdio.h>
#include <stdlib.h>

edPlace_t const ed_places[LAYER_COUNT] = {
    [LAYER_DOODADS] = { S_MENU_DOODADS, "war3map.doo", sizeof(dooDoodad_t), offsetof(dooFile_t, doodads),
                        offsetof(dooDoodad_t, pos), W3F_DOO },
    [LAYER_UNITS] = { S_MENU_UNITS, "war3mapUnits.doo", sizeof(dooUnit_t), offsetof(unitsFile_t, units),
                      offsetof(dooUnit_t, pos), W3F_UNITS },
    [LAYER_PATHING] = { S_MENU_PATHING },
    [LAYER_REGIONS] = { S_MENU_REGIONS, "war3map.w3r", sizeof(w3rRegion_t), offsetof(w3rFile_t, regions),
                        offsetof(w3rRegion_t, rect), W3F_W3R },
    [LAYER_CAMERAS] = { S_MENU_CAMERAS, "war3map.w3c", sizeof(w3cCamera_t), offsetof(w3cFile_t, cameras),
                        offsetof(w3cCamera_t, target), W3F_W3C },
};

edList_t *Ed_List(edLayer_t layer) {
    return ed.doc.place[layer] ? (edList_t *)((uint8_t *)ed.doc.place[layer] + ed_places[layer].list) : NULL;
}

float *Ed_Pos(edLayer_t layer, uint32_t index) {
    return (float *)(Ed_List(layer)->recs + index * ed_places[layer].size + ed_places[layer].pos);
}

/* A map file's decoded struct; NULL when the map has no such file or keeps it as read. */
static void *Ed_Decoded(cstring_t name) {
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, name);
    return file ? file->data : NULL;
}

/* A command leaves the history. A delete that is done, a placement that is undone and a modify hold a record, which
 * goes with it; a terrain or tileset edit always holds its vertices (and Modify Tileset its tile lists), Map Properties
 * its files, the Object Editor its object file and war3map.wts, and any edit the pathing cells it rebuilt. */
void Ed_Drop(edCmd_t *cmd, bool done) {
    Ed_PathFree(cmd);
    if (cmd->kind == CMD_GROUP) Ed_GroupFree(cmd, done);
    else if (cmd->kind == CMD_PROPS) Ed_PropsFree(cmd->rec.props);
    else if (cmd->kind == CMD_OBJECTS) Ed_ObjFree(cmd->rec.objs);
    else if (cmd->kind == CMD_FILES) Ed_FilesFree(cmd->rec.files);
    else if (cmd->kind == CMD_RESIZE) Ed_ResizeFree(cmd->rec.resize);
    else if (cmd->kind == CMD_MISC) Ed_MiscFree(cmd->rec.misc);
    else if (cmd->kind >= CMD_TERRAIN) Ed_TerrainFree(cmd);
    else if (cmd->kind == CMD_SCRIPT) Ed_ScriptFree(&cmd->rec.script);
    else if (cmd->kind == CMD_TRIGGERS) Ed_TrigFree(cmd->rec.trig);
    else if (cmd->kind == CMD_MODIFY || (cmd->kind == CMD_DELETE && done) || (cmd->kind == CMD_PLACE && !done))
        W3_ReleaseRecord(ed_places[cmd->layer].kind, &cmd->rec);
}

void Ed_Close(void) {
    edDoc_t *doc = &ed.doc;
    if (!doc->open) return;
    Ed_BatchEnd(); /* an open batch of this map joins its history, which goes with it */
    FOR_LOOP(i, doc->count) Ed_Drop(&doc->history[i], i < doc->done);
    Ed_ClipClose(); /* its records are of this map's file versions */
    Ed_AssetsClose();
    W3Map_Free(&doc->map);
    free(doc->orig);
    free(ed.brush.before);
    Ed_TerrainClose();
    Ed_ScriptReset(), Ed_MapScriptReset(), Ed_FilesSaved(), Ed_ImportReset(), Ed_SoundReset();
    Ed_ModelsClose();
    ed.re->RegisterMap(NULL);
    memset(doc, 0, sizeof(*doc));
    ed.sel.index = -1, ed.drag = DRAG_NONE, ed.brush.before = NULL, edoe.copied = 0;
    Ed_SelStale();
    Ed_ObjList();
    Ed_Changed(NULL, CHANGE_MAP); /* the AI's revision of this map is gone with it (ed_changes.c) */
}

/* The archive orig (size bytes, NULL when it did not read; the document takes it) as the map at a game path. The map
 * in the editor stays until the new one has been read: a map that does not open costs nothing. A decoded file that
 * does not write back as read stays raw, so a save can never change it. */
static bool Ed_OpenArchive(cstring_t path, uint8_t *orig, uint32_t size) {
    w3MapDoc_t map;
    char err[160] = "";
    if (!orig || !W3Map_Open(&map, orig, size, err, sizeof(err))) {
        if (orig) W3Map_Free(&map);
        free(orig);
        return Ed_Fail(S_ERROR_CANTLOAD, path, "%s", orig ? err : "out of memory"), false;
    }
    W3Map_Decode(&map);
    FOR_EACH_ARRAY(w3MapFile_t, file, map.files) {
        if (!file->data || W3Map_RoundTrips(file)) continue;
        fprintf(stderr, "editor: %s of %s is kept as read: %s\n", file->name, path, file->note);
        W3_FreeFile(file->kind, file->data), file->data = NULL;
    }
    w3MapFile_t const *w3e = W3Map_Find(&map, "war3map.w3e");
    if (!w3e || !w3e->data) {
        W3Map_Free(&map);
        free(orig);
        return Ed_Fail(S_ERROR_CANTLOAD, path, "no terrain the editor reads (war3map.w3e)"), false;
    }
    Ed_Close();
    edDoc_t *doc = &ed.doc;
    doc->map = map, doc->orig = orig, ARRAY_COUNT(doc->orig) = (uint32_t)size;
    snprintf(doc->path, sizeof(doc->path), "%s", path);
    Ed_AssetsOpen(); /* before the terrain and the renderer read anything of it */
    if (!ed.ei.FS_LoosePath(path, doc->disk, sizeof(doc->disk))) doc->disk[0] = '\0';
    doc->unnamed = map.held > ARRAY_COUNT(map.files) + map.dropped ? map.held - ARRAY_COUNT(map.files) - map.dropped : 0;
    FOR_LOOP(i, LAYER_COUNT) doc->place[i] = ed_places[i].file ? Ed_Decoded(ed_places[i].file) : NULL;
    doc->w3e = Ed_Decoded("war3map.w3e"), doc->wpm = Ed_Decoded("war3map.wpm");
    doc->w3i = Ed_Decoded("war3map.w3i");
    Ed_PathOpen();
    Ed_TerrainOpen();
    Ed_PaletteOpen();
    Ed_DoodadOpen();
    doc->open = true;
    Ed_UnitOpen();
    Ed_ObjList();
    ed.sel.index = -1;
    ed.re->RegisterMap(path);
    Ed_ResetCamera();
    if (doc->unnamed)
        fprintf(stderr, "editor: %s holds %u files no name reaches; only an unchanged save keeps them\n", path, doc->unnamed);
    ed.status[0] = '\0';
    Ed_TabsOnOpen();
    Ed_Changed(NULL, CHANGE_MAP);
    return true;
}

/* A disk file's bytes and size; NULL when it does not read. */
static uint8_t *Ed_ReadDisk(cstring_t disk, uint32_t *size) {
    FILE *f = fopen(disk, "rb");
    long const n = f && !fseek(f, 0, SEEK_END) ? ftell(f) : -1;
    uint8_t *data = n > 0 ? malloc((size_t)n) : NULL;
    bool const ok = data && !fseek(f, 0, SEEK_SET) && fread(data, 1, (size_t)n, f) == (size_t)n;
    if (f) fclose(f);
    if (!ok) return free(data), NULL;
    return *size = (uint32_t)n, data;
}

/* Open a map by its game path, as the game data or the user's folder holds it. */
bool Ed_Open(cstring_t path) {
    void *buf;
    int const size = ed.ei.FS_ReadFile(path, &buf);
    if (size <= 0) return Ed_Fail(S_ERROR_CANTOPEN, path, "not in the game data or the user's folder"), false;
    uint8_t *orig = malloc((size_t)size);
    if (orig) memcpy(orig, buf, (size_t)size);
    ed.ei.FS_FreeFile(buf);
    return Ed_OpenArchive(path, orig, (uint32_t)size) && Ed_RecentAdd(path);
}

bool Ed_OpenFile(cstring_t path, cstring_t disk) {
    uint32_t size = 0;
    uint8_t *orig = Ed_ReadDisk(disk, &size);
    if (!orig) return Ed_Fail(S_ERROR_CANTOPEN, disk, "the map just written does not read back"), false;
    return Ed_OpenArchive(path, orig, size);
}

/* Every decoded file writes the bytes it was read (or last written) as, and none was taken out (Gameplay Constants
 * without its custom data takes war3mapMisc.txt out, ed_misc.c): orig still holds the document. */
static bool Ed_Unchanged(void) {
    w3MapDoc_t const *map = &ed.doc.map;
    if (ARRAY_COUNT(map->files) + map->dropped + ed.doc.unnamed < map->held) return false;
    if (Ed_FilesTouched()) return false; /* a file joined or left the archive, or a raw one changed (ed_filecmd.c) */
    FOR_EACH_ARRAY(w3MapFile_t, file, ed.doc.map.files) if (W3Map_Changed(file)) return false;
    return true;
}

/* After a new archive was written: it becomes orig, and each decoded file's bytes what it wrote, so the next save
 * compares with this one. */
static bool Ed_Rebase(cstring_t disk) {
    uint32_t size = 0;
    uint8_t *data = Ed_ReadDisk(disk, &size);
    if (!data) return Ed_Fail(S_ERROR_CANTOPEN, disk, "the saved map does not read back"), false;
    free(ed.doc.orig);
    ed.doc.orig = data, ARRAY_COUNT(ed.doc.orig) = size, Ed_FilesSaved();
    FOR_EACH_ARRAY(w3MapFile_t, file, ed.doc.map.files) {
        uint8_t *out;
        uint32_t len;
        char err[160];
        if (!file->data || !W3Map_EncodeFile(file, &out, &len, err, sizeof(err))) continue;
        free(file->bytes);
        file->bytes = out, ARRAY_COUNT(file->bytes) = len;
    }
    ed.doc.map.held = ARRAY_COUNT(ed.doc.map.files) + ed.doc.map.dropped + ed.doc.unnamed; /* what orig holds now */
    return true;
}

/* Write the document to a disk file: the archive as it was when no file changed, else a new one. A save (backup)
 * first keeps the file it replaces as its backup (ed_backup.c); test-play's copy has none. */
static bool Ed_Write(cstring_t disk, bool backup) {
    char err[256] = "";
    Ed_BatchEnd(); /* the saved state is a point of the history: a batch's edits are in it first */
    /* changed triggers write the script first (ed_mapscript.c), so the check reads what they make of it */
    if (Ed_TrigStale()) Ed_MapScriptSave();
    if (!Ed_ScriptReady(false)) return false; /* a changed script with errors is not written, as World Editor's */
    ed.status[0] = '\0'; /* before the script is written: what that says stays on the status bar after the save */
    if (backup && !(Ed_Orig(disk) && Ed_Backup(disk))) return false; /* the first save over a foreign map keeps it */
    /* World Editor writes the script on every save: a changed map's generated parts follow its files, and a map
     * without a script (New Map's) gets the whole one (ed_mapscript.c) */
    if (!Ed_Unchanged() || Ed_ScriptMissing()) Ed_MapScriptSave();
    if (Ed_Unchanged()) {
        FILE *f = fopen(disk, "wb");
        bool ok = f && fwrite(ed.doc.orig, 1, ARRAY_COUNT(ed.doc.orig), f) == ARRAY_COUNT(ed.doc.orig);
        if (f && fclose(f)) ok = false;
        return ok ? true : (Ed_Fail(S_ERROR_CANTSAVE, disk, "the file does not write"), false);
    }
    if (ed.doc.unnamed)
        return Ed_Fail(S_ERROR_CANTSAVE, ed.doc.path, "it holds %u files no name reaches; saving the changes would "
                       "lose them", ed.doc.unnamed), false;
    Ed_Minimap(); /* the changed map's war3mapMap.blp and war3map.mmp, as World Editor saves them */
    if (!W3Map_Save(&ed.doc.map, disk, err, sizeof(err))) return Ed_Fail(S_ERROR_CANTSAVE, disk, "%s", err), false;
    return Ed_Rebase(disk);
}

bool Ed_Save(void) {
    if (!ed.doc.open || !ed.doc.disk[0] || !Ed_Write(ed.doc.disk, true)) return false;
    ed.doc.saved = (int32_t)ed.doc.done;
    Ed_ConsoleLog(EDP_TOAST_SUCCESS, "Saved map");
    Edp_Toast(EDP_TOAST_SUCCESS, "Saved map");
    return true;
}

/* Save under a map path in the user's own folder (Maps\...), which the document takes as its own. */
bool Ed_SaveAs(cstring_t path) {
    PATHSTR disk;
    if (!ed.doc.open) return false;
    if (!ed.ei.FS_UserMapPath(path, disk, sizeof(disk)))
        return Ed_Fail(S_ERROR_CANTSAVE, path, "not a map path below Maps, such as Maps\\MyMap.w3x"), false;
    Ed_TrigCheckSaveAs(path); /* Yes to the trigger check's question saves here, not at the document's path */
    if (!Ed_Write(disk, true)) return false;
    snprintf(ed.doc.path, sizeof(ed.doc.path), "%s", path);
    snprintf(ed.doc.disk, sizeof(ed.doc.disk), "%s", disk);
    ed.doc.saved = (int32_t)ed.doc.done;
    Ed_TabsSyncActive();
    Ed_ConsoleLog(EDP_TOAST_SUCCESS, "Saved map copy");
    Edp_Toast(EDP_TOAST_SUCCESS, "Saved map");
    return Ed_RecentAdd(ed.doc.path);
}

/* The document as a test copy at a map path in the user's folder; the document keeps its own path. */
bool Ed_WriteCopy(cstring_t path) {
    PATHSTR disk;
    if (!ed.ei.FS_UserMapPath(path, disk, sizeof(disk)))
        return Ed_Fail(S_ERROR_CANTSAVE, path, "not a map path below Maps"), false;
    return Ed_Write(disk, false);
}

bool Ed_Dirty(void) { return ed.doc.open && (ed.doc.saved != (int32_t)ed.doc.done || Ed_BatchOpen()); }
/* An open batch is an edit Undo can take back, and the end of the redo branch, which it drops when it joins */
bool Ed_CanUndo(void) { return ed.doc.open && (ed.doc.done > 0 || Ed_BatchOpen()); }
bool Ed_CanRedo(void) { return ed.doc.open && ed.doc.done < ed.doc.count && !Ed_BatchOpen(); }
/* While a batch is open its last edit is the one Undo takes back first: the history's top is an older edit, and on a
 * map with none yet history[done - 1] was history[-1], read by ed_spawn and the Edit menu (the editor crashed). An
 * empty batch: Undo ends it and takes back the history's top. */
edCmd_t const *Ed_UndoCmd(void) {
    edCmd_t const *last = Ed_BatchLast();
    return last ? last : ed.doc.open && ed.doc.done > 0 ? &ed.doc.history[ed.doc.done - 1] : NULL;
}
edCmd_t const *Ed_RedoCmd(void) { return Ed_CanRedo() ? &ed.doc.history[ed.doc.done] : NULL; }

/* Take record index out of its layer's list into rec, or put rec back at index. */
static void Ed_Remove(edLayer_t layer, uint32_t index, void *rec) {
    edList_t *list = Ed_List(layer);
    size_t const size = ed_places[layer].size;
    uint8_t *at = list->recs + index * size;
    memcpy(rec, at, size);
    memmove(at, at + size, (ARRAY_COUNT(list->recs) - index - 1) * size);
    ARRAY_COUNT(list->recs)--;
}

static bool Ed_Insert(edLayer_t layer, uint32_t index, void const *rec) {
    edList_t *list = Ed_List(layer);
    size_t const size = ed_places[layer].size;
    uint8_t *grown = realloc(list->recs, (ARRAY_COUNT(list->recs) + 1) * size);
    if (!grown) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory: a record could not be put in"), false;
    memmove(grown + (index + 1) * size, grown + index * size, (ARRAY_COUNT(list->recs) - index) * size);
    memcpy(grown + index * size, rec, size);
    list->recs = grown, ARRAY_COUNT(list->recs)++;
    return true;
}

/* Run an edit forward (do, redo) or back (undo); the record it touched is selected, unless it is gone. A terrain,
 * tileset, Map Properties or Object Editor edit leaves the selection as it is. A delete takes its record out forward,
 * a placement back; a modify swaps the list's record with its own either way. False when a record could not be put
 * in. */
bool Ed_Apply(edCmd_t *cmd, bool forward) {
    bool ok = true;
    if (cmd->kind == CMD_GROUP) return Ed_GroupApply(cmd, forward);
    if (cmd->kind == CMD_PROPS) return Ed_PropsApply(cmd->rec.props, forward), true;
    if (cmd->kind == CMD_OBJECTS) return Ed_ObjApply(cmd->rec.objs, forward), true;
    if (cmd->kind == CMD_FILES) return Ed_FilesApply(cmd->rec.files, forward), Ed_ImportReset(), Ed_SoundReset(), true;
    if (cmd->kind == CMD_RESIZE) return Ed_ResizeApply(cmd->rec.resize, forward), true;
    if (cmd->kind == CMD_MISC) return Ed_MiscApply(cmd->rec.misc, forward), true;
    if (cmd->kind >= CMD_TERRAIN) {
        Ed_TerrainApply(cmd, forward);
        return true;
    }
    if (cmd->kind == CMD_SCRIPT) return Ed_ScriptApply(&cmd->rec.script, forward), true;
    if (cmd->kind == CMD_TRIGGERS) return Ed_TrigApply(cmd->rec.trig, forward), true;
    bool const out = cmd->kind == CMD_DELETE ? forward : !forward;
    bool const kept = cmd->kind == CMD_MOVE || cmd->kind == CMD_MODIFY;
    size_t const size = ed_places[cmd->layer].size;
    uint8_t swap[sizeof(cmd->rec)];
    uint8_t *at = cmd->kind == CMD_MODIFY ? Ed_List(cmd->layer)->recs + cmd->index * size : NULL;
    if (cmd->kind == CMD_MOVE) {
        float *pos = Ed_Pos(cmd->layer, cmd->index);
        memcpy(pos, forward ? cmd->to : cmd->from, sizeof(cmd->to)), pos[2] = cmd->z[forward];
    }
    else if (at) memcpy(swap, at, size), memcpy(at, &cmd->rec, size), memcpy(&cmd->rec, swap, size);
    else if (out) Ed_Remove(cmd->layer, cmd->index, &cmd->rec);
    else ok = Ed_Insert(cmd->layer, cmd->index, &cmd->rec);
    ed.sel = (edPick_t){ cmd->layer, !kept && (out || !ok) ? -1 : (int32_t)cmd->index };
    Ed_SelStale(); /* the set of several (ed_select.c) names records by index: it is this record alone again */
    if (ok) Ed_StartApply(cmd, forward);
    return ok;
}

/* A new edit, already applied: the map is at a new revision (ed_changes.c), and the edit joins ed_begin's batch,
 * which keeps it until ed_end puts them into the history as one (ed_batch.c), or the history itself. */
void Ed_Push(edCmd_t const *cmd) {
    edCmd_t own = *cmd;
    own.req = Ed_AgentReq(); /* which AI request made it, 0 the user (ed_agent.c): Revert and ed_undo read it */
    Ed_Changed(&own, CHANGE_EDIT);
    if (!Ed_BatchTake(&own)) Ed_History(&own);
}

/* An applied edit into the history: it ends the redo branch, and the history forgets its oldest edit when full. The
 * history owns what the command holds. A batch's edits come here at ed_end, their revisions already counted. */
void Ed_History(edCmd_t const *cmd) {
    edDoc_t *doc = &ed.doc;
    for (uint32_t i = doc->done; i < doc->count; i++) Ed_Drop(&doc->history[i], false);
    if (doc->saved > (int32_t)doc->done) doc->saved = -1;
    doc->count = doc->done;
    if (doc->count == ED_MAX_HISTORY) {
        Ed_Drop(&doc->history[0], true);
        memmove(doc->history, doc->history + 1, (ED_MAX_HISTORY - 1) * sizeof(*doc->history));
        doc->count--, doc->done--, doc->saved = doc->saved > 0 ? doc->saved - 1 : -1;
    }
    doc->history[doc->count++] = *cmd;
    doc->done = doc->count;
    Ed_MeleeSync();
}

/* An edit in the middle of a drag ends the drag first, so the move joins the history before it. */
void Ed_Undo(void) {
    Ed_EndDrag(), Ed_BatchEnd(); /* an open batch is the last edit: undo takes it back whole */
    if (!Ed_CanUndo()) return;
    edCmd_t *cmd = &ed.doc.history[--ed.doc.done];
    if (cmd->melee) Ed_MeleeToggle(); /* before the edit goes: Map Properties' Undo puts its own war3map.w3i back */
    Ed_Apply(cmd, false), Ed_PathApply(cmd, false);
    Ed_Changed(cmd, CHANGE_UNDO);
}

void Ed_Redo(void) {
    Ed_EndDrag(), Ed_BatchEnd();
    if (!Ed_CanRedo()) return;
    edCmd_t *cmd = &ed.doc.history[ed.doc.done++];
    Ed_Apply(cmd, true), Ed_PathApply(cmd, true);
    if (cmd->melee) Ed_MeleeToggle();
    Ed_Changed(cmd, CHANGE_REDO);
}

/* A drag ended: the record is at to already; the history learns where it came from. The pathing under a doodad's
 * footprint, which stayed where it stood during the drag, is rebuilt where it stood and where it stands. The record
 * still has the z it had at from: at to it stands on the ground there, as high over it as it was (ed_height.c). It
 * kept its z before, so one dragged up a hill sank into it. */
void Ed_Move(edLayer_t layer, uint32_t index, float const from[2], float const to[2]) {
    float const z = Ed_Pos(layer, index)[2];
    edCmd_t cmd = { .kind = CMD_MOVE, .layer = layer, .index = index, .from = { from[0], from[1] },
                    .to = { to[0], to[1] }, .z = { z, Ed_MovedZ(layer, index, (float[]){ from[0], from[1], z }, to) } };
    Ed_PathPlace(&cmd);
    Ed_Apply(&cmd, true);
    Ed_PathEnd(&cmd);
    Ed_Push(&cmd);
}

void Ed_Delete(edLayer_t layer, uint32_t index) {
    Ed_EndDrag();
    edCmd_t cmd = { .kind = CMD_DELETE, .layer = layer, .index = index };
    Ed_PathPlace(&cmd);
    Ed_Apply(&cmd, true);
    Ed_PathEnd(&cmd);
    Ed_Push(&cmd);
}

/* A new record at the end of its layer's list, selected, as one edit; the pathing under its footprint is rebuilt.
 * False, and nothing changed, when the map has no such list the editor reads or the record does not fit in memory. */
bool Ed_Place(edLayer_t layer, void const *rec) {
    edList_t const *list = Ed_List(layer);
    Ed_EndDrag();
    if (!list) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "no %s the editor reads", ed_places[layer].file), false;
    edCmd_t cmd = { .kind = CMD_PLACE, .layer = layer, .index = ARRAY_COUNT(list->recs) };
    memcpy(&cmd.rec, rec, ed_places[layer].size);
    Ed_PathPlace(&cmd);
    if (!Ed_Apply(&cmd, true)) return Ed_PathFree(&cmd), false;
    Ed_PathEnd(&cmd);
    Ed_Push(&cmd);
    return true;
}

/* Record index of a list replaced by rec, which the edit takes with its strings, as one edit: a properties dialog's
 * OK, or where a region or camera stands after a drag (ed_objprops.c, ed_region.c, ed_camera.c). The pathing and
 * shadows under a doodad as it was and as it is are rebuilt. */
void Ed_Modify(edLayer_t layer, uint32_t index, void const *rec) {
    Ed_EndDrag();
    edCmd_t cmd = { .kind = CMD_MODIFY, .layer = layer, .index = index };
    memcpy(&cmd.rec, rec, ed_places[layer].size);
    Ed_PathPlace(&cmd);
    Ed_Apply(&cmd, true);
    Ed_PathEnd(&cmd);
    Ed_Push(&cmd);
}

/* Test-play's arguments for the game: the data in use, the edition the map needs (a .w3x is The Frozen Throne's, a
 * .w3m plays in the edition the editor runs), the map, then Test Map's options (ed_testmap.c: +set applies before the
 * map loads wherever it stands). They point into static storage. */
bool Ed_TestPlayArgs(cstring_t map, cstring_t const **args, uint32_t *count) {
    static cstring_t list[5 + ED_TESTMAP_ARGS];
    cstring_t const data = ed.ei.CvarString("data", "");
    size_t const len = strlen(map);
    bool const w3x = len > 4 && !strcasecmp(map + len - 4, ".w3x");
    if (!*data) return Ed_Fail(S_ERROR_CANTEXECUTE, map, "no game data folder is set (the data cvar)"), false;
    bool const tft = w3x || atoi(ed.ei.CvarString("fs_expansion", "0"));
    list[0] = "-data", list[1] = data, list[2] = tft ? "-tft" : "-roc", list[3] = "+map", list[4] = map;
    *args = list, *count = 5 + Ed_TestMapArgs(list + 5);
    return true;
}
