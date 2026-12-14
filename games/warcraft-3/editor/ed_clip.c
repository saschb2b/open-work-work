/*
 * ed_clip.c - cut, copy and paste of placed doodads and units (docs/editor/clipboard.md). Copy keeps deep copies of
 * the selected records, each with where it stood from the selection's main object and how high over the ground. Paste
 * makes the pointer carry them: a left click on the map puts copies down around the ground point under it as one edit
 * (ed_group.c's CMD_GROUP of CMD_PLACE, named World Editor's "Paste Doodads" or "Paste Units"), and the pointer keeps
 * carrying them until Escape or another tool. Cut is Copy, then the selection's Delete.
 *
 * TODO: World Editor 1.29.2's own paste (its keys, that a click puts the objects down and the pasting goes on, how it
 * previews them) is its code's and not measured on the retail editor; its data gives the menu's and toolbar's items,
 * WESTRING_PASTEMODE and the undo names.
 */
#include "ed_clip.h"
#include "ed_batch.h"
#include "ed_clipterrain.h"
#include "ed_doodad.h"
#include "ed_group.h"
#include "ed_region.h"
#include "ed_select.h"
#include "ed_sym.h"
#include "ed_unit.h"
#include "games/warcraft-3/common/w3_models.h"
#include "games/warcraft-3/common/w3_placing.h"
#include <stdlib.h>

#define ED_CLIP_LAYERS (LAYER_UNITS + 1) // the layers whose records the clipboard holds: doodads and units

/* One object on the clipboard: its record, owned (W3_ReleaseRecord), whose pos is not read. */
typedef struct {
    edLayer_t layer;
    float at[2]; /* x and y from the selection's main object, which a paste puts under the pointer */
    float lift;  /* z over the ground where it stood: a paste keeps it over the ground where it lands */
    union { dooDoodad_t doodad; dooUnit_t unit; } rec;
} edClip_t;

/* The clipboard, the doodads before the units, and whether the pointer carries it. The records are of the open map's
 * file versions, so it is emptied when the map closes. */
static struct {
    ARRAY(edClip_t, items);
    bool pasting;
} edc;

static float Ed_ClipGround(float const pos[2]) { return W3_GroundZ(ed.doc.w3e, NULL, pos); }
static uint32_t *Ed_ClipNumber(edLayer_t layer, void *rec) {
    return layer == LAYER_DOODADS ? &((dooDoodad_t *)rec)->editorId : &((dooUnit_t *)rec)->editorId;
}

uint32_t Ed_ClipCount(void) { return ARRAY_COUNT(edc.items); }
void Ed_ClipCancel(void) { edc.pasting = false; }

/* Whether the pointer carries the clipboard; a brush or a palette object chosen since ends it. */
bool Ed_ClipPasting(void) {
    if (!ed.doc.open || ed.brush.tool >= 0 || edd.object >= 0 || edu.object >= 0 || edr.add) edc.pasting = false;
    return edc.pasting;
}

void Ed_ClipClose(void) {
    FOR_EACH_ARRAY(edClip_t, it, edc.items) W3_ReleaseRecord(ed_places[it->layer].kind, &it->rec);
    free(edc.items);
    edc.items = NULL, ARRAY_COUNT(edc.items) = 0, edc.pasting = false;
    Ed_ClipTerrClear();
}

bool Ed_CanCopy(void) { return ed.doc.open && !Ed_ScriptShown() && (Ed_SelCount() || Ed_ClipTerrSelected()); }
bool Ed_CanPaste(void) { return ed.doc.open && !Ed_ScriptShown() && (Ed_ClipCount() || Ed_ClipTerrHas()); }

/* The selected doodads and units, and the selected vertices (ed_clipterrain.c), replace what the clipboard held; with
 * vertices the objects are measured from the vertex nearest the main object, which pastes turn and snap about. A
 * record that cannot be copied is left out (W3_CopyRecord logs it); without memory the clipboard keeps what it had. */
void Ed_CmdCopy(void) {
    uint32_t const count = Ed_SelCount();
    uint32_t n = 0;
    bool const land = Ed_ClipTerrSelected();
    Ed_EndDrag();
    if (!count && !land) return;
    edClip_t *items = calloc(MAX(count, 1), sizeof(*items));
    if (!items) return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory to copy %u objects", count);
    float main[2] = { 0, 0 };
    if (count) memcpy(main, Ed_Pos(ed.sel.layer, (uint32_t)ed.sel.index), sizeof(main));
    Ed_ClipTerrPivot(main, !count);
    FOR_LOOP(l, ED_CLIP_LAYERS) FOR_LOOP(i, Ed_List(l) ? ARRAY_COUNT(Ed_List(l)->recs) : 0) {
        float const *pos = Ed_Pos(l, i);
        edClip_t *it = &items[n];
        if (n == count || !Ed_Selected(l, i)) continue;
        if (!W3_CopyRecord(ed_places[l].kind, ed.doc.place[l], Ed_List(l)->recs + i * ed_places[l].size, &it->rec)) continue;
        it->layer = l, it->at[0] = pos[0] - main[0], it->at[1] = pos[1] - main[1], it->lift = pos[2] - Ed_ClipGround(pos);
        n++;
    }
    Ed_ClipClose();
    edc.items = items, ARRAY_COUNT(edc.items) = n;
    if (land) Ed_ClipTerrCopy(main);
}

/* Cut: the selection copied, then deleted as one edit. Nothing is deleted that did not reach the clipboard; the
 * selected vertices are copied and stay, as a map has no ground to leave in their place. */
void Ed_CmdCut(void) {
    uint32_t const count = Ed_SelCount();
    Ed_CmdCopy();
    if (count && Ed_ClipCount() == count) Ed_SelDelete();
}

/* Paste: the pointer carries the clipboard from here on, with no other tool in its way. */
void Ed_CmdPaste(void) {
    Ed_EndDrag();
    if (!Ed_CanPaste()) return;
    ed.brush.tool = -1, edd.object = edu.object = -1, edr.add = false;
    edc.pasting = true;
}

/* The clipboard mirrored or turned about its main object by the transform (m0 x + m1 y, m2 x + m3 y), each object's
 * place from the main one and its facing, but a building's, item's or start location's (Ed_UnitFixedFacing), and the
 * pointer carrying it. It stays so for the pastes after, and the next mirror or turn adds to it. TODO: whether World
 * Editor 1.29.2 keeps the clipboard turned, and how it previews it, is its code's; not measured. */
static void Ed_ClipTurn(int8_t const m[4]) {
    FOR_EACH_ARRAY(edClip_t, it, edc.items) {
        float const x = it->at[0], y = it->at[1];
        it->at[0] = m[0] * x + m[1] * y, it->at[1] = m[2] * x + m[3] * y;
        if (it->layer == LAYER_DOODADS) it->rec.doodad.angle = Ed_TurnFacing(m, it->rec.doodad.angle);
        else if (!Ed_UnitFixedFacing(it->rec.unit.id)) it->rec.unit.angle = Ed_TurnFacing(m, it->rec.unit.angle);
    }
    Ed_ClipTerrTurn(m);
    if (!Ed_ClipPasting()) Ed_CmdPaste();
}

void Ed_CmdPasteFlipH(void) { Ed_ClipTurn((int8_t[]){ -1, 0, 0, 1 }); }
void Ed_CmdPasteFlipV(void) { Ed_ClipTurn((int8_t[]){ 1, 0, 0, -1 }); }
void Ed_CmdPasteRotCW(void) { Ed_ClipTurn((int8_t[]){ 0, 1, -1, 0 }); }
void Ed_CmdPasteRotCCW(void) { Ed_ClipTurn((int8_t[]){ 0, -1, 1, 0 }); }

/* Whether the map has a start location of a clipboard record's player: a player has one start, so a paste leaves a
 * second one out. */
static bool Ed_ClipStartTaken(edClip_t const *it) {
    edList_t const *list = Ed_List(LAYER_UNITS);
    dooUnit_t const *recs = (dooUnit_t const *)list->recs;
    if (it->layer != LAYER_UNITS || it->rec.unit.id != (uint32_t)W3_START_LOCATION) return false;
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) if (recs[i].id == it->rec.unit.id && recs[i].player == it->rec.unit.player) return true;
    return false;
}

/* Where a clipboard object stands when the main one stands at x, y: as far from it as copied, as high over the
 * ground there as it was over the ground it was copied from. */
static void Ed_ClipPos(edClip_t const *it, float x, float y, float pos[3]) {
    pos[0] = x + it->at[0], pos[1] = y + it->at[1];
    pos[2] = Ed_ClipGround(pos) + it->lift;
}

/* Copies of the clipboard's records at the ends of their lists, around the ground point x, y, as one edit. Each gets
 * the next creation number of its list. A record that cannot be copied, one whose map has no list for it and a start
 * location its player already has are left out, logged. With vertices on the clipboard x, y moves onto the nearest
 * vertex, and the vertices go down first, so each object stands over the pasted ground: one edit, "Paste Terrain". */
static void Ed_ClipPasteAt(float x, float y) {
    uint32_t last[ED_CLIP_LAYERS] = { 0 }, next[ED_CLIP_LAYERS] = { 0 }, n = 0;
    bool const land = Ed_ClipTerrHas();
    edCmd_t *cmds = calloc(MAX(Ed_ClipCount(), 1), sizeof(*cmds));
    if (!cmds) return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory to paste %u objects", Ed_ClipCount());
    if (land) Ed_ClipTerrSnap(&x, &y), Ed_BatchBegin(), Ed_BatchName(S_UNDO_PASTE_TERRAIN), Ed_ClipTerrPaste(x, y);
    FOR_LOOP(l, ED_CLIP_LAYERS) FOR_LOOP(i, Ed_List(l) ? ARRAY_COUNT(Ed_List(l)->recs) : 0) {
        next[l] = MAX(next[l], *Ed_ClipNumber(l, Ed_List(l)->recs + i * ed_places[l].size) + 1);
        last[l] = i + 1;
    }
    FOR_EACH_ARRAY(edClip_t, it, edc.items) {
        edCmd_t *c = &cmds[n];
        if (!Ed_List(it->layer) || Ed_ClipStartTaken(it)) {
            fprintf(stderr, "editor: paste leaves out a record of %s: %s\n", ed_places[it->layer].file, Ed_List(it->layer) ? "its player has a start location" : "the map has no such file the editor reads");
            continue;
        }
        *c = (edCmd_t){ .kind = CMD_PLACE, .layer = it->layer, .index = last[it->layer] };
        if (!W3_CopyRecord(ed_places[it->layer].kind, ed.doc.place[it->layer], &it->rec, &c->rec)) continue;
        Ed_ClipPos(it, x, y, (float *)((uint8_t *)&c->rec + ed_places[it->layer].pos));
        *Ed_ClipNumber(it->layer, &c->rec) = next[it->layer]++;
        last[it->layer]++, n++;
    }
    if (n) Ed_GroupRun(cmds, n, cmds[0].layer == LAYER_DOODADS ? S_UNDO_PASTE_DOODAD : S_UNDO_PASTE_UNIT);
    if (land) Ed_BatchClose();
    free(cmds);
}

/* A press on the map: while the pointer carries the clipboard the left button puts it down on the ground under it,
 * and the pasting goes on. */
bool Ed_ClipPress(SDL_Event const *e) {
    vec3_t hit;
    if (e->button.button != SDL_BUTTON_LEFT || !Ed_ClipPasting()) return false;
    if (ed.re->TraceLocation(&ed.view, e->button.x, e->button.y, &hit)) Ed_ClipPasteAt(hit.x, hit.y);
    return true;
}

/* What the pointer carries: an outline where a click would put each object, as the palettes' placing preview is, the
 * first ED_CLIP_GHOSTS of them, and the block of vertices it would write. */
void Ed_DrawPasting(struct nk_command_buffer *out) {
    vec3_t hit;
    if (!Ed_ClipPasting() || !ed.over_map || ed.drag != DRAG_NONE) return;
    if (!ed.re->TraceLocation(&ed.view, ed.pointer.x, ed.pointer.y, &hit)) return;
    if (Ed_ClipTerrHas()) Ed_ClipTerrSnap(&hit.x, &hit.y), Ed_DrawTerrPasting(out, hit.x, hit.y);
    FOR_LOOP(i, MIN(Ed_ClipCount(), ED_CLIP_GHOSTS)) {
        float pos[3];
        Ed_ClipPos(&edc.items[i], hit.x, hit.y, pos);
        Ed_DrawOutline(out, pos);
    }
}
