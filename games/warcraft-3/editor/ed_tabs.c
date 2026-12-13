/*
 * ed_tabs.c - multi-tab map state management over editor/edp_doc.h (ed_tabs.h).
 * Inactive tabs hold their own edDoc_t, camera, selection and layer visibility in memory; switching tabs swaps
 * ed.doc and re-registers the newly active map with the renderer without losing undo history or unsaved edits.
 */
#include "ed_tabs.h"
#include "ed_batch.h"
#include "ed_changes.h"
#include "ed_doodad.h"
#include "ed_unit.h"
#include "ed_models.h"
#include "ed_object.h"
#include "ed_select.h"
#include "ed_import.h"
#include "ed_sound.h"
#include "ed_mapscript.h"
#include "ed_filecmd.h"
#include "ed_newmap.h"
#include "ed_clip.h"
#include "ed_assets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    edDoc_t doc;
    vec2_t cam_pos;
    vec3_t cam_angles;
    float cam_dist, cam_fov;
    bool layers[LAYER_COUNT];
    edPick_t sel;
    bool stored; /* true while this tab is inactive and owns doc's heap allocations */
} edTabSlot_t;

static struct {
    edpDocMgr_t mgr;
    bool switching;
    uint32_t pending_close;
} edtabs;

static cstring_t Ed_TabBaseName(cstring_t path) {
    if (!path || !*path) return "Untitled";
    cstring_t const b = strrchr(path, '\\'), f = strrchr(path, '/');
    return b > f ? b + 1 : f ? f + 1 : path;
}

static void Ed_TabStashActive(edTabSlot_t *slot) {
    if (!slot || !ed.doc.open) return;
    Ed_BatchEnd(); /* a batch belongs to the map it was opened on: it joins that map's history before it leaves */
    slot->doc = ed.doc;
    slot->cam_pos = ed.cam.pos, slot->cam_angles = ed.cam.angles;
    slot->cam_dist = ed.cam.dist, slot->cam_fov = ed.cam.fov;
    memcpy(slot->layers, ed.layers, sizeof(slot->layers));
    slot->sel = ed.sel, slot->stored = true;
    /* Detach ed.doc without freeing its heap allocations (now owned by slot->doc). */
    Ed_ClipClose();
    Ed_AssetsClose(); /* the next map must not draw this one's imports */
    Ed_TerrainClose();
    Ed_ScriptReset(), Ed_MapScriptReset(), Ed_FilesSaved(), Ed_ImportReset(), Ed_SoundReset();
    Ed_ModelsClose();
    ed.re->RegisterMap(NULL);
    memset(&ed.doc, 0, sizeof(ed.doc));
    ed.sel.index = -1, ed.drag = DRAG_NONE, ed.brush.before = NULL, edoe.copied = 0;
    Ed_SelStale();
}

static void Ed_TabRestore(edTabSlot_t *slot) {
    if (!slot || !slot->stored) return;
    ed.doc = slot->doc;
    memset(&slot->doc, 0, sizeof(slot->doc));
    slot->stored = false;
    ed.cam.pos = slot->cam_pos, ed.cam.angles = slot->cam_angles;
    ed.cam.dist = slot->cam_dist, ed.cam.fov = slot->cam_fov;
    memcpy(ed.layers, slot->layers, sizeof(ed.layers));
    ed.sel = slot->sel;
    Ed_AssetsOpen();
    ed.re->RegisterMap(ed.doc.path);
    Ed_TerrainOpen();
    Ed_PaletteOpen(), Ed_DoodadOpen(), Ed_UnitOpen(), Ed_ObjList();
    Ed_SelStale();
    /* Push any in-memory terrain/shadow edits to the renderer so the switched tab renders its latest state. */
    Ed_Redraw();
    Ed_Changed(NULL, CHANGE_MAP); /* another map in front: what the AI read was of the one before (ed_changes.c) */
}

static void Ed_TabFreeSlot(edTabSlot_t *slot) {
    if (!slot) return;
    if (slot->stored && slot->doc.open) {
        edDoc_t const saved = ed.doc;
        ed.doc = slot->doc;
        Ed_Close();
        ed.doc = saved;
    }
    free(slot);
}

static void Ed_OnDeactivate(uint32_t id, void *user) {
    (void)id;
    Ed_TabStashActive(user);
}

static void Ed_OnActivate(uint32_t id, void *user) {
    (void)id;
    Ed_TabRestore(user);
}

static void Ed_OnCloseRequest(uint32_t id, void *user) {
    (void)user;
    if (!Edp_DocsActivate(&edtabs.mgr, id)) return;
    if (Ed_Dirty()) {
        edtabs.pending_close = id;
        Ed_Ask(AFTER_NONE);
        return;
    }
    Ed_TabsCloseActive();
}

static void Ed_OnNewRequest(void) { Ed_CmdNewMap(); }

void Ed_TabsInit(void) {
    memset(&edtabs, 0, sizeof(edtabs));
    edpDocCallbacks_t const cb = {
        .on_activate = Ed_OnActivate,
        .on_deactivate = Ed_OnDeactivate,
        .on_close_request = Ed_OnCloseRequest,
        .on_new_request = Ed_OnNewRequest,
    };
    Edp_DocsInit(&edtabs.mgr, &cb);
}

void Ed_TabsShutdown(void) {
    FOR_LOOP(i, edtabs.mgr.count) {
        edTabSlot_t *slot = edtabs.mgr.tabs[i].user;
        if (slot) Ed_TabFreeSlot(slot);
    }
    Edp_DocsShutdown(&edtabs.mgr);
}

/* Synchronizes the active tab after Ed_Open or Ed_NewMap loads a map into ed.doc. */
void Ed_TabsOnOpen(void) {
    if (!ed.doc.open) return;
    edpDocTab_t *cur = Edp_DocsActive(&edtabs.mgr);
    cstring_t const title = Ed_TabBaseName(ed.doc.path);
    if (!cur) {
        edTabSlot_t *slot = calloc(1, sizeof(*slot));
        if (slot) Edp_DocsAdd(&edtabs.mgr, title, ed.doc.path, slot, true);
    } else {
        Edp_DocsUpdate(&edtabs.mgr, cur->id, title, ed.doc.path, Ed_Dirty());
    }
}

/* Opens a map in a new tab (or switches to it if already open) without discarding the current tab. */
bool Ed_TabsOpenNew(cstring_t path) {
    int32_t const existing = Edp_DocsFindPath(&edtabs.mgr, path);
    if (existing >= 0) return Edp_DocsActivate(&edtabs.mgr, edtabs.mgr.tabs[existing].id);
    if (edtabs.mgr.count >= EDP_MAX_DOCS) return false;
    edTabSlot_t *slot = calloc(1, sizeof(*slot));
    if (!slot) return false;
    /* Stash current active tab before loading the new map into ed.doc. */
    edpDocTab_t *prev = Edp_DocsActive(&edtabs.mgr);
    if (prev && ed.doc.open) Ed_TabStashActive(prev->user);
    uint32_t const id = Edp_DocsAdd(&edtabs.mgr, Ed_TabBaseName(path), path, slot, false);
    edtabs.mgr.active = Edp_DocsFind(&edtabs.mgr, id);
    if (!Ed_Open(path)) {
        Edp_DocsRemove(&edtabs.mgr, id);
        free(slot);
        if (prev) Ed_TabRestore(prev->user);
        return false;
    }
    Edp_DocsUpdate(&edtabs.mgr, id, Ed_TabBaseName(ed.doc.path), ed.doc.path, Ed_Dirty());
    return true;
}

void Ed_TabsSyncActive(void) {
    edpDocTab_t *cur = Edp_DocsActive(&edtabs.mgr);
    if (!cur || !ed.doc.open) return;
    Edp_DocsUpdate(&edtabs.mgr, cur->id, Ed_TabBaseName(ed.doc.path), ed.doc.path, Ed_Dirty());
}

uint32_t Ed_TabsCount(void) { return edtabs.mgr.count; }
uint32_t Ed_TabsActiveId(void) {
    edpDocTab_t *cur = Edp_DocsActive(&edtabs.mgr);
    return cur ? cur->id : 0;
}

bool Ed_TabsSwitch(uint32_t id) { return Edp_DocsActivate(&edtabs.mgr, id); }

void Ed_TabsCloseActive(void) {
    edpDocTab_t *cur = Edp_DocsActive(&edtabs.mgr);
    if (!cur) return;
    uint32_t const id = cur->id;
    edTabSlot_t *slot = cur->user;
    if (ed.doc.open) Ed_Close();
    edtabs.mgr.tabs[edtabs.mgr.active].user = NULL;
    Edp_DocsRemove(&edtabs.mgr, id);
    free(slot);
}

void Ed_TabsDrawBar(struct nk_context *nk, struct nk_rect bounds, bool modal_lock) {
    Ed_TabsSyncActive();
    Edp_DocsDrawBar(&edtabs.mgr, nk, bounds, modal_lock);
}
