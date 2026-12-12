/*
 * ed_inspector.c - Live Selection Inspector and Map Overview (ed_inspector.h).
 * Every edit creates a full W3_CopyRecord copy and commits through Ed_Modify so undo, redo, models, pathing and
 * shadows stay completely consistent.
 */
#include "ed_inspector.h"
#include "ed_doodad.h"
#include "ed_unit.h"
#include "ed_region.h"
#include "ed_objprops.h"
#include "ed_props.h"
#include "ed_scen.h"
#include "ed_melee.h"
#include "ed_viewsel.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ED_RAD2DEG (180.0f / 3.14159265f) // degrees per radian for human-friendly angle inspection
#define ED_DEG2RAD (3.14159265f / 180.0f) // radians per degree for storing unit/doodad facing

static struct {
    bool sec_xform;
    bool sec_props;
    bool sec_map;
    bool sec_actions;
    edLayer_t last_layer;
    int32_t last_index;
    char name_buf[128];
} edi;

void Ed_InspectorInit(void) {
    memset(&edi, 0, sizeof(edi));
    edi.sec_xform = edi.sec_props = edi.sec_map = edi.sec_actions = true;
    edi.last_index = -1;
}

static bool Ed_CommitUnit(uint32_t idx, dooUnit_t const *orig, dooUnit_t const *edited) {
    dooUnit_t copy;
    if (!W3_CopyRecord(W3F_UNITS, ed.doc.place[LAYER_UNITS], orig, &copy)) return false;
    copy.pos[0] = edited->pos[0], copy.pos[1] = edited->pos[1], copy.pos[2] = edited->pos[2];
    copy.angle = edited->angle, copy.player = edited->player;
    copy.life = edited->life, copy.mana = edited->mana, copy.level = edited->level, copy.gold = edited->gold;
    Ed_Modify(LAYER_UNITS, idx, &copy);
    return true;
}

static bool Ed_CommitDoodad(uint32_t idx, dooDoodad_t const *orig, dooDoodad_t const *edited) {
    dooDoodad_t copy;
    if (!W3_CopyRecord(W3F_DOO, ed.doc.place[LAYER_DOODADS], orig, &copy)) return false;
    memcpy(copy.pos, edited->pos, sizeof(copy.pos));
    memcpy(copy.scale, edited->scale, sizeof(copy.scale));
    copy.angle = edited->angle, copy.variation = edited->variation, copy.life = edited->life;
    Ed_Modify(LAYER_DOODADS, idx, &copy);
    return true;
}

static void Ed_InspectUnit(struct nk_context *nk, uint32_t idx) {
    unitsFile_t const *f = ed.doc.place[LAYER_UNITS];
    if (!f || idx >= ARRAY_COUNT(f->units)) return;
    dooUnit_t const *orig = &f->units[idx];
    dooUnit_t u = *orig;
    char id[8];
    snprintf(id, sizeof(id), "%.4s", (char const *)&u.id);
    Edp_PropStatic(nk, "Type ID", id);
    bool changed = false;
    if (Edp_Section(nk, "Transform", &edi.sec_xform)) {
        changed |= Edp_PropFloat(nk, "Pos X", &u.pos[0], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Y", &u.pos[1], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Z", &u.pos[2], 8.0f, -4096.0f, 8192.0f);
        float deg = u.angle * ED_RAD2DEG;
        if (Edp_PropFloat(nk, "Facing", &deg, 5.0f, -360.0f, 360.0f)) u.angle = deg * ED_DEG2RAD, changed = true;
    }
    if (Edp_Section(nk, "Unit", &edi.sec_props)) {
        int32_t owner = (int32_t)u.player;
        if (Edp_PropInt(nk, "Owner", &owner, 1, 0, MAP_WIDE_PLAYER_SLOTS + 3)) u.player = (uint32_t)owner, changed = true;
        changed |= Edp_PropInt(nk, "Life %", &u.life, 5, -1, 100);
        changed |= Edp_PropInt(nk, "Mana", &u.mana, 10, -1, 100000);
        int32_t lvl = (int32_t)u.level, gold = (int32_t)u.gold;
        if (Edp_PropInt(nk, "Level", &lvl, 1, 1, 100)) u.level = (uint32_t)lvl, changed = true;
        if (Edp_PropInt(nk, "Gold", &gold, 500, 0, 1000000)) u.gold = (uint32_t)gold, changed = true;
    }
    if (changed) Ed_CommitUnit(idx, orig, &u);
    Edp_Separator(nk);
    nk_layout_row_dynamic(nk, 26.0f, 2);
    if (nk_button_label(nk, "Focus")) Ed_CmdViewSelection();
    if (Ed_HasObjectProps() && Edp_ButtonAccent(nk, "Properties...")) Ed_CmdObjectProps();
}

static void Ed_InspectDoodad(struct nk_context *nk, uint32_t idx) {
    dooFile_t const *f = ed.doc.place[LAYER_DOODADS];
    if (!f || idx >= ARRAY_COUNT(f->doodads)) return;
    dooDoodad_t const *orig = &f->doodads[idx];
    dooDoodad_t d = *orig;
    char id[8];
    snprintf(id, sizeof(id), "%.4s", (char const *)&d.id);
    Edp_PropStatic(nk, "Doodad ID", id);
    bool changed = false;
    if (Edp_Section(nk, "Transform", &edi.sec_xform)) {
        changed |= Edp_PropFloat(nk, "Pos X", &d.pos[0], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Y", &d.pos[1], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Z", &d.pos[2], 8.0f, -4096.0f, 8192.0f);
        float deg = d.angle * ED_RAD2DEG;
        if (Edp_PropFloat(nk, "Angle", &deg, 5.0f, -360.0f, 360.0f)) d.angle = deg * ED_DEG2RAD, changed = true;
        changed |= Edp_PropFloat(nk, "Scale X", &d.scale[0], 0.05f, 0.05f, 20.0f);
        changed |= Edp_PropFloat(nk, "Scale Y", &d.scale[1], 0.05f, 0.05f, 20.0f);
        changed |= Edp_PropFloat(nk, "Scale Z", &d.scale[2], 0.05f, 0.05f, 20.0f);
    }
    if (Edp_Section(nk, "Doodad", &edi.sec_props)) {
        int32_t var = (int32_t)d.variation, life = (int32_t)d.life;
        if (Edp_PropInt(nk, "Variation", &var, 1, 0, 20)) d.variation = (uint32_t)var, changed = true;
        if (Edp_PropInt(nk, "Life %", &life, 5, 0, 100)) d.life = (uint8_t)life, changed = true;
    }
    if (changed) Ed_CommitDoodad(idx, orig, &d);
    Edp_Separator(nk);
    nk_layout_row_dynamic(nk, 26.0f, 2);
    if (nk_button_label(nk, "Focus")) Ed_CmdViewSelection();
    if (Ed_HasObjectProps() && Edp_ButtonAccent(nk, "Properties...")) Ed_CmdObjectProps();
}

static void Ed_InspectRegion(struct nk_context *nk, uint32_t idx) {
    w3rFile_t const *f = ed.doc.place[LAYER_REGIONS];
    if (!f || idx >= ARRAY_COUNT(f->regions)) return;
    w3rRegion_t const *orig = &f->regions[idx];
    if (edi.last_layer != LAYER_REGIONS || edi.last_index != (int32_t)idx) {
        snprintf(edi.name_buf, sizeof(edi.name_buf), "%s", orig->name ? orig->name : "");
        edi.last_layer = LAYER_REGIONS, edi.last_index = (int32_t)idx;
    }
    float rect[4] = { orig->rect[0], orig->rect[1], orig->rect[2], orig->rect[3] };
    uint8_t rgb[4] = { orig->color[2], orig->color[1], orig->color[0], 255 }; /* w3r stores BGR */
    bool changed = false;
    bool name_commit = false;
    if (Edp_Section(nk, "Region", &edi.sec_props)) {
        name_commit = Edp_PropText(nk, "Name", edi.name_buf, sizeof(edi.name_buf));
        changed |= Edp_PropFloat(nk, "Min X", &rect[0], 32.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Min Y", &rect[1], 32.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Max X", &rect[2], 32.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Max Y", &rect[3], 32.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropColor(nk, "Color", rgb);
    }
    if (changed || (name_commit && Ed_NameOk(LAYER_REGIONS, (int32_t)idx, edi.name_buf))) {
        w3rRegion_t copy;
        if (W3_CopyRecord(W3F_W3R, f, orig, &copy)) {
            memcpy(copy.rect, rect, sizeof(rect));
            copy.color[0] = rgb[2], copy.color[1] = rgb[1], copy.color[2] = rgb[0];
            if (name_commit && edi.name_buf[0]) {
                char *dup = malloc(strlen(edi.name_buf) + 1);
                if (dup) strcpy(dup, edi.name_buf), free(copy.name), copy.name = dup;
            }
            Ed_Modify(LAYER_REGIONS, idx, &copy);
        }
    }
    Edp_Separator(nk);
    nk_layout_row_dynamic(nk, 26.0f, 2);
    if (nk_button_label(nk, "Focus")) Ed_CmdViewSelection();
    if (Edp_ButtonAccent(nk, "Properties...")) Ed_OpenObject(LAYER_REGIONS, idx);
}

static void Ed_InspectCamera(struct nk_context *nk, uint32_t idx) {
    w3cFile_t const *f = ed.doc.place[LAYER_CAMERAS];
    if (!f || idx >= ARRAY_COUNT(f->cameras)) return;
    w3cCamera_t const *orig = &f->cameras[idx];
    w3cCamera_t c = *orig;
    bool changed = false;
    if (Edp_Section(nk, "Camera", &edi.sec_props)) {
        Edp_PropStatic(nk, "Name", c.name ? c.name : "");
        changed |= Edp_PropFloat(nk, "Target X", &c.target[0], 32.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Target Y", &c.target[1], 32.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Z Offset", &c.zoffset, 16.0f, -2048.0f, 4096.0f);
        changed |= Edp_PropFloat(nk, "Rotation", &c.rotation, 2.0f, -360.0f, 360.0f);
        changed |= Edp_PropFloat(nk, "Pitch", &c.aoa, 2.0f, 0.0f, 360.0f);
        changed |= Edp_PropFloat(nk, "Distance", &c.distance, 50.0f, 200.0f, 10000.0f);
        changed |= Edp_PropFloat(nk, "FOV", &c.fov, 1.0f, 15.0f, 120.0f);
        changed |= Edp_PropFloat(nk, "Far Clip", &c.farz, 100.0f, 500.0f, 20000.0f);
    }
    if (changed) {
        w3cCamera_t copy;
        if (W3_CopyRecord(W3F_W3C, f, orig, &copy)) {
            copy.target[0] = c.target[0], copy.target[1] = c.target[1], copy.zoffset = c.zoffset;
            copy.rotation = c.rotation, copy.aoa = c.aoa, copy.distance = c.distance;
            copy.fov = c.fov, copy.farz = c.farz;
            Ed_Modify(LAYER_CAMERAS, idx, &copy);
        }
    }
    Edp_Separator(nk);
    nk_layout_row_dynamic(nk, 26.0f, 2);
    if (nk_button_label(nk, "View")) Ed_ViewCameraAt(idx);
    if (Edp_ButtonAccent(nk, "Properties...")) Ed_OpenCamera(idx);
}

static void Ed_InspectOverview(struct nk_context *nk) {
    edpTheme_t const *t = Edp_Theme();
    if (!ed.doc.open) {
        nk_layout_row_dynamic(nk, 24.0f, 1);
        nk_label_colored(nk, "No map open.", NK_TEXT_LEFT, t->text_muted);
        return;
    }
    if (Edp_Section(nk, "Map Overview", &edi.sec_map)) {
        char dim[48], counts[48], tileset[16], melee[ED_MAX_STRING];
        snprintf(dim, sizeof(dim), "%ux%u tiles", ed.doc.w3e ? ed.doc.w3e->width - 1 : 0, ed.doc.w3e ? ed.doc.w3e->height - 1 : 0);
        snprintf(tileset, sizeof(tileset), "%c", ed.doc.w3e ? (char)ed.doc.w3e->tileset : '?');
        edList_t const *lu = Ed_List(LAYER_UNITS), *ld = Ed_List(LAYER_DOODADS);
        edList_t const *lr = Ed_List(LAYER_REGIONS), *lc = Ed_List(LAYER_CAMERAS);
        Ed_MeleeStatus(melee, sizeof(melee));
        Edp_PropStatic(nk, "File", ed.doc.path);
        Edp_PropStatic(nk, "Dimensions", dim);
        Edp_PropStatic(nk, "Tileset", tileset);
        snprintf(counts, sizeof(counts), "%u", lu ? ARRAY_COUNT(lu->recs) : 0);
        Edp_PropStatic(nk, "Units", counts);
        snprintf(counts, sizeof(counts), "%u", ld ? ARRAY_COUNT(ld->recs) : 0);
        Edp_PropStatic(nk, "Doodads", counts);
        snprintf(counts, sizeof(counts), "%u / %u", lr ? ARRAY_COUNT(lr->recs) : 0, lc ? ARRAY_COUNT(lc->recs) : 0);
        Edp_PropStatic(nk, "Regions / Cams", counts);
        Edp_PropStatic(nk, "Status", melee[0] ? melee : "Custom");
    }
    if (Edp_Section(nk, "Quick Actions", &edi.sec_actions)) {
        nk_layout_row_dynamic(nk, 26.0f, 1);
        if (Ed_HasProps() && nk_button_label(nk, "Map Properties...")) Ed_CmdMapDescription();
        if (Ed_HasProps() && nk_button_label(nk, "Scenario & Players...")) Ed_CmdPlayers();
        if (nk_button_label(nk, "Modify Tileset...")) Ed_CmdModifyTileset();
        if (Edp_ButtonAccent(nk, "Test Map")) Ed_TestPlay();
    }
}

void Ed_InspectorPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    (void)panel;
    nk_flags const fl = Ed_BarFlags(); /* flush in its dock, as every docked panel */
    if (nk_begin(nk, "ed_inspector", bounds, fl)) {
        if (!ed.doc.open || ed.sel.index < 0) Ed_InspectOverview(nk);
        else if (ed.sel.layer == LAYER_UNITS) Ed_InspectUnit(nk, (uint32_t)ed.sel.index);
        else if (ed.sel.layer == LAYER_DOODADS) Ed_InspectDoodad(nk, (uint32_t)ed.sel.index);
        else if (ed.sel.layer == LAYER_REGIONS) Ed_InspectRegion(nk, (uint32_t)ed.sel.index);
        else if (ed.sel.layer == LAYER_CAMERAS) Ed_InspectCamera(nk, (uint32_t)ed.sel.index);
        else Ed_InspectOverview(nk);
    }
    nk_end(nk);
}
