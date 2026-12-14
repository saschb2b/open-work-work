/*
 * ed_objprops.c - World Editor's Unit Properties and Doodad Properties dialogs (docs/editor/object-properties.md). A
 * double-click on a placed object, or Edit Properties of the Edit menu with one selected, opens the dialog of its file
 * on a copy of its record (W3_CopyRecord). The pages are World Editor's: General for every object; Inventory for a
 * hero or a unit whose abilList holds AInv; Items Dropped for units, buildings and heroes, and in The Frozen Throne's
 * war3map.doo for destructables. Each control writes the copy, each number field when OK reads it; OK replaces the
 * record with the copy as one edit (CMD_MODIFY) unless the two write the same bytes, Cancel drops the copy. The
 * viewport draws the record as it then is (ed_models.c), and a doodad's edit rebuilds the pathing and shadows under it
 * as it was and as it is (ed_path.c).
 * Items Dropped edits the record's own sets as an item table (ed_tables_items.c's list, docs/editor/creep-drops.md).
 * TODO: which areas and pages World Editor 1.29.2 shows for each kind of object is its code's, as are its Random Unit,
 * Abilities and Description pages and choosing an inventory item; not compared.
 */
#include "ed_objprops.h"
#include "ed_dialogkeys.h"
#include "ed_doodad.h"
#include "ed_names.h"
#include "ed_props.h"
#include "ed_region.h"
#include "ed_tables.h"
#include "ed_unit.h"
#include <math.h>
#include <stdlib.h>

#define ED_OBJ_EDIT_H 20.0f // pixels; a number field the layout gives only a width (RotationEdit_Size=40): as high as
                            // the dialog's 20-pixel menus, a Windows edit box's height in World Editor's dialogs
#define ED_OBJ_TAB_PAD 12.0f // pixels; a page tab's room beside its text, as the Map Properties tabs'
#define ED_ABIL_GATE MAKEFOURCC('A', 'w', 'r', 'p')  // abilList: a way gate, with a destination
#define ED_ABIL_INV MAKEFOURCC('A', 'I', 'n', 'v')   // abilList: an inventory, which a hero always has

typedef enum { OT_GENERAL, OT_INVENTORY, OT_DROPS, OT_COUNT } edObjTab_t;

/* The number fields; each has a label and an edit part and a string (ed_obj_fields). */
typedef enum {
    OF_ROT, OF_HP, OF_MANA, OF_LEVEL, OF_STR, OF_AGI, OF_INT, OF_GOLD,
    OF_DROT, OF_DHP, OF_SX, OF_SY, OF_SZ,
    OF_COUNT
} edObjField_t;

static struct {
    edObjPart_t label, edit;
    edObjString_t text;
    bool real; /* a float field: facing and scale, which keep their stored value unless edited */
    w3UnitField_t unit; /* the placement field W3_SetUnitField writes, for the facing, life, mana, level and gold */
} const ed_obj_fields[OF_COUNT] = {
    [OF_ROT] = { OU_ROT_LABEL, OU_ROT_EDIT, O_ROTATION, true, W3_UF_FACING },
    [OF_HP] = { OU_HP_LABEL, OU_HP_EDIT, O_HITPOINTS, .unit = W3_UF_LIFE },
    [OF_MANA] = { OU_MANA_LABEL, OU_MANA_EDIT, O_MANA, .unit = W3_UF_MANA },
    [OF_LEVEL] = { OU_LEVEL_LABEL, OU_LEVEL_EDIT, O_LEVEL, .unit = W3_UF_LEVEL },
    [OF_STR] = { OU_STR_LABEL, OU_STR_EDIT, O_STR },
    [OF_AGI] = { OU_AGI_LABEL, OU_AGI_EDIT, O_AGI },
    [OF_INT] = { OU_INT_LABEL, OU_INT_EDIT, O_INT },
    [OF_GOLD] = { OU_RES_LABEL, OU_RES_EDIT, O_GOLD, .unit = W3_UF_GOLD },
    [OF_DROT] = { OD_ROT_LABEL, OD_ROT_EDIT, O_DROTATION, true },
    [OF_DHP] = { OD_HP_LABEL, OD_HP_EDIT, O_DLIFE },
    [OF_SX] = { OD_SX_LABEL, OD_SX_EDIT, O_SX, true },
    [OF_SY] = { OD_SY_LABEL, OD_SY_EDIT, O_SY, true },
    [OF_SZ] = { OD_SZ_LABEL, OD_SZ_EDIT, O_SZ, true },
};

/* The open dialog: the record it edits and its copy, what the tables say about it, its page and its fields' texts
 * as shown when it opened and as edited. */
static struct {
    edLayer_t layer;
    uint32_t index;
    union { dooDoodad_t doodad; dooUnit_t unit; } rec;
    bool held;                        /* rec holds a copy the dialog owns */
    w3UnitKind_t kind;                /* a unit's; W3_UK_COUNT for an id no table lists */
    w3UnitRow_t const *row;           /* a unit's, building's or hero's tables; NULL otherwise */
    edButton_t *button;               /* a unit's or item's palette entry: its name and icon */
    edObject_t const *object;         /* a doodad's or destructable's palette entry */
    edObjTab_t tab;
    bool custom;                      /* Items Dropped: Use Custom Item Table is chosen */
    w3iItemTable_t sets;              /* the custom sets as edited, written into the copy at OK (Ed_ObjKeepSets) */
    int32_t srow, sitem;              /* their chosen set and item (ed_tables_items.c's list); -1 none */
    nk_bool defatts;                  /* Use Default Attributes */
    char text[OF_COUNT][ED_OBJ_NUMBER], shown[OF_COUNT][ED_OBJ_NUMBER];
    bool enter;                       /* Enter was pressed in a field: the dialog's default button, OK */
    bool mute;                        /* the press that opened the dialog is not yet let go: not the dialog's */
} ed_op;

/* ------------------------------------------------------------------------------------------------ the record */

static w3FileKind_t Ed_ObjKind(void) { return ed_places[ed_op.layer].kind; }
static void *Ed_ObjFile(void) { return ed.doc.place[ed_op.layer]; }
static void *Ed_ObjOriginal(void) { return Ed_List(ed_op.layer)->recs + ed_op.index * ed_places[ed_op.layer].size; }
static bool Ed_IsUnit(void) { return ed_op.layer == LAYER_UNITS; }
static bool Ed_Living(void) { return ed_op.kind <= W3_UK_HERO; } /* a unit, building or hero */
static bool Ed_Destruct(void) { return ed_op.object && ed_op.object->table == W3_PLACE_DESTRUCTS; }

/* The item table and sets of the record: war3mapUnits.doo subversion 11 and war3map.doo version 8 have the table. */
static uint32_t *Ed_DropTable(void) { return Ed_IsUnit() ? &ed_op.rec.unit.dropTable : &ed_op.rec.doodad.dropTable; }
static dooDropSet_t **Ed_DropSets(void) { return Ed_IsUnit() ? &ed_op.rec.unit.drops : &ed_op.rec.doodad.drops; }
static uint32_t *Ed_DropCount(void) {
    return Ed_IsUnit() ? &ARRAY_COUNT(ed_op.rec.unit.drops) : &ARRAY_COUNT(ed_op.rec.doodad.drops);
}
static bool Ed_HasTableField(void) {
    return Ed_IsUnit() ? ((unitsFile_t const *)Ed_ObjFile())->subver >= 11
                       : ((dooFile_t const *)Ed_ObjFile())->version >= 8;
}

static void Ed_FreeDrops(dooDropSet_t *sets, uint32_t n) {
    FOR_LOOP(i, n) free(sets[i].items);
    free(sets);
}

/* No custom sets: none in the copy and none being edited. */
static void Ed_ClearDrops(void) {
    Ed_FreeDrops(*Ed_DropSets(), *Ed_DropCount());
    *Ed_DropSets() = NULL, *Ed_DropCount() = 0;
    Ed_TbFreeSets(&ed_op.sets), ed_op.srow = ed_op.sitem = -1;
}

/* The copy's sets as the item table list edits them (war3map.w3i's item, chance then id); none when memory runs out
 * (logged), so OK keeps the record's. */
static void Ed_ObjEditSets(void) {
    uint32_t const n = *Ed_DropCount();
    dooDropSet_t const *from = *Ed_DropSets();
    ed_op.srow = ed_op.sitem = -1;
    if (!n || !(ed_op.sets.sets = Ed_TbGrow(NULL, 0, n, sizeof(w3iItemSet_t)))) return;
    ARRAY_COUNT(ed_op.sets.sets) = n;
    FOR_LOOP(s, n) {
        uint32_t const k = ARRAY_COUNT(from[s].items);
        w3iItemSet_t *to = &ed_op.sets.sets[s];
        if (k && !(to->items = Ed_TbGrow(NULL, 0, k, sizeof(w3iItem_t)))) return Ed_TbFreeSets(&ed_op.sets);
        FOR_LOOP(i, k) to->items[i] = (w3iItem_t){ from[s].items[i].chance, from[s].items[i].id };
        ARRAY_COUNT(to->items) = k;
    }
}

/* OK with Use Custom Item Table: the edited sets become the copy's, as its file keeps them (id, then chance). Out of
 * memory (logged) the copy keeps its sets. */
static void Ed_ObjKeepSets(void) {
    uint32_t const n = ARRAY_COUNT(ed_op.sets.sets);
    dooDropSet_t *sets = n ? Ed_TbGrow(NULL, 0, n, sizeof(*sets)) : NULL;
    if (n && !sets) return;
    FOR_LOOP(s, n) {
        w3iItemSet_t const *from = &ed_op.sets.sets[s];
        uint32_t const k = ARRAY_COUNT(from->items);
        if (k && !(sets[s].items = Ed_TbGrow(NULL, 0, k, sizeof(dooDrop_t)))) return Ed_FreeDrops(sets, n);
        FOR_LOOP(i, k) sets[s].items[i] = (dooDrop_t){ from->items[i].id, from->items[i].chance };
        ARRAY_COUNT(sets[s].items) = k;
    }
    Ed_FreeDrops(*Ed_DropSets(), *Ed_DropCount());
    *Ed_DropSets() = sets, *Ed_DropCount() = n;
}

static bool Ed_HasObject(void) {
    return ed.doc.open && ed.sel.index >= 0 && (ed.sel.layer == LAYER_DOODADS || ed.sel.layer == LAYER_UNITS) &&
           Ed_List(ed.sel.layer) && (uint32_t)ed.sel.index < ARRAY_COUNT(Ed_List(ed.sel.layer)->recs);
}

/* Whether the selection is a region or a camera, whose properties dialogs are ed_region.c's and ed_camera.c's. */
static bool Ed_HasRegionOrCamera(void) {
    return ed.doc.open && ed.sel.index >= 0 && (ed.sel.layer == LAYER_REGIONS || ed.sel.layer == LAYER_CAMERAS) &&
           Ed_List(ed.sel.layer) && (uint32_t)ed.sel.index < ARRAY_COUNT(Ed_List(ed.sel.layer)->recs);
}

bool Ed_HasObjectProps(void) { return (Ed_HasObject() || Ed_HasRegionOrCamera()) && ed.dialog == DLG_NONE; }

static void Ed_ObjClose(void) {
    Ed_TbFreeSets(&ed_op.sets);
    if (ed_op.held) W3_ReleaseRecord(Ed_ObjKind(), &ed_op.rec);
    ed_op.held = false, ed.dialog = DLG_NONE;
}

/* A float shown as World Editor's fields show it: whole degrees, a scale in percent; "%g" of the value. */
static void Ed_ShowNumber(edObjField_t f, double v) {
    snprintf(ed_op.shown[f], ED_OBJ_NUMBER, ed_obj_fields[f].real ? "%g" : "%.0f", v);
}

/* Each number field from the record as it opened: a facing in degrees; life in percent, W3_UNIT_OWN as full; mana
 * W3_UNIT_OWN as UnitBalance.slk's manaN; attributes 0 (Use Default Attributes) as UnitBalance.slk's. */
static void Ed_ObjFields(void) {
    dooUnit_t const *u = &ed_op.rec.unit;
    dooDoodad_t const *d = &ed_op.rec.doodad;
    if (Ed_IsUnit()) {
        Ed_ShowNumber(OF_ROT, round(RAD2DEG(u->angle)));
        Ed_ShowNumber(OF_HP, u->life < 0 ? W3_UNIT_FULL : u->life);
        Ed_ShowNumber(OF_MANA, u->mana < 0 && ed_op.row ? ed_op.row->mana : (double)MAX(u->mana, 0));
        Ed_ShowNumber(OF_LEVEL, u->level), Ed_ShowNumber(OF_GOLD, u->gold);
        ed_op.defatts = !u->stats[0] && !u->stats[1] && !u->stats[2];
        FOR_LOOP(i, 3)
            Ed_ShowNumber(OF_STR + i, ed_op.defatts && ed_op.row ? ed_op.row->stats[i] : u->stats[i]);
    } else {
        Ed_ShowNumber(OF_DROT, round(RAD2DEG(d->angle))), Ed_ShowNumber(OF_DHP, d->life);
        FOR_LOOP(i, 3) Ed_ShowNumber(OF_SX + i, d->scale[i] * 100.0);
    }
    memcpy(ed_op.text, ed_op.shown, sizeof(ed_op.text));
}

/* The fields edited into the copy, each one whose text changed: a facing in degrees from 0 to 360, life in percent
 * (full as W3_UNIT_OWN), mana (manaN as W3_UNIT_OWN), a level from 1 to MaxHeroLevel, a scale in percent; the
 * attributes as their fields say, or 0 with Use Default Attributes.
 * TODO: World Editor 1.29.2's bounds for each field are its code's; the life and level ones here are the data's. */
static void Ed_ObjWrite(void) {
    dooUnit_t *u = &ed_op.rec.unit;
    dooDoodad_t *d = &ed_op.rec.doodad;
    FOR_LOOP(f, OF_COUNT) {
        double const v = atof(ed_op.text[f]);
        int32_t const n = (int32_t)v;
        if (!strcmp(ed_op.text[f], ed_op.shown[f])) continue;
        switch ((edObjField_t)f) {
        case OF_ROT: case OF_HP: case OF_MANA: case OF_LEVEL: case OF_GOLD:
            W3_SetUnitField(u, ed_op.row, &(w3UnitSet_t){ ed_obj_fields[f].unit, v, edo.max_level });
            break;
        case OF_DROT: d->angle = W3_Radians(v); break;
        case OF_DHP: d->life = (uint8_t)MAX(0, MIN(n, W3_UNIT_FULL)); break;
        case OF_SX: case OF_SY: case OF_SZ: d->scale[f - OF_SX] = (float)(v / 100.0); break;
        default: break;
        }
    }
    if (Ed_IsUnit() && ed_op.kind == W3_UK_HERO)
        FOR_LOOP(i, 3) u->stats[i] = ed_op.defatts ? 0 : (uint32_t)MAX(atoi(ed_op.text[OF_STR + i]), 0);
}

/* OK: the copy becomes the record as one edit, unless it writes the record's bytes: then nothing changed. */
static void Ed_ObjOK(void) {
    Ed_ObjWrite();
    if (ed_op.custom) Ed_ObjKeepSets();
    if (W3_SameRecord(Ed_ObjKind(), Ed_ObjFile(), &ed_op.rec, Ed_ObjOriginal())) return Ed_ObjClose();
    Ed_Modify(ed_op.layer, ed_op.index, &ed_op.rec);
    ed_op.held = false;
    Ed_ObjClose();
}

/* Open the selection's dialog on a copy of its record, on its General page. A record the codec does not copy (out of
 * memory, logged) opens nothing. */
void Ed_CmdObjectProps(void) {
    if (!Ed_HasObjectProps()) return;
    if (Ed_HasRegionOrCamera()) return Ed_OpenObject(ed.sel.layer, (uint32_t)ed.sel.index);
    memset(&ed_op, 0, sizeof(ed_op));
    ed_op.layer = ed.sel.layer, ed_op.index = (uint32_t)ed.sel.index;
    if (!W3_CopyRecord(Ed_ObjKind(), Ed_ObjFile(), Ed_ObjOriginal(), &ed_op.rec))
        return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "the record does not copy");
    ed_op.held = ed_op.mute = true, ed_op.kind = W3_UK_COUNT;
    uint32_t const id = ed_op.rec.unit.id; /* both records begin with the id */
    if (Ed_IsUnit()) {
        W3_UnitKind(&edu.tables, id, &ed_op.kind);
        ed_op.row = Ed_Living() ? W3_UnitRow(&edu.tables, id) : NULL;
        FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == id) ed_op.button = &o->b;
    } else {
        FOR_EACH_ARRAY(edObject_t, o, edd.objects) if (o->row->id == id) ed_op.object = o;
    }
    ed_op.custom = *Ed_DropCount() > 0, edtb.sub = TBS_NONE;
    Ed_ObjEditSets();
    Ed_ObjFields();
    ed.dialog = DLG_OBJPROPS;
}

/* ------------------------------------------------------------------------------------------------ the dialog */

static struct nk_rect Ed_At(edObjPart_t p, float x, float y) {
    edRect_t const r = edo.parts[p];
    return nk_rect(x + (float)r.x, y + (float)r.y, (float)r.w, (float)r.h);
}

static void Ed_PutAt(struct nk_rect r) { Ed_Put(r.x, r.y, r.w, r.h); }

/* A label at part p of the area at x, y, at least its text wide, a label high when the part has no size (as the Map
 * Properties dialog's: World Editor's font is narrower than the editor's). */
static void Ed_ObjLabel(edObjPart_t p, float x, float y, cstring_t text) {
    struct nk_rect r = Ed_At(p, x, y);
    r.w = MAX(r.w, Ed_TextWidth(text)), r.h = r.h ? r.h : (float)ed.lay[LAY_LABEL].height;
    Ed_PutAt(r);
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* A checkbox or radio button's rectangle at part p: its box and text wide at least, a label high without a size. */
static struct nk_rect Ed_Box(edObjPart_t p, float x, float y, cstring_t text) {
    struct nk_rect r = Ed_At(p, x, y);
    r.w = MAX(r.w, Ed_TextWidth(text) + ED_CHECK_W), r.h = r.h ? r.h : (float)ed.lay[LAY_LABEL].height;
    return r;
}

/* A number field: its label and its edit box, greyed and read-only while it cannot be used; Enter in it is OK. */
static void Ed_ObjField(edObjField_t f, float x, float y, bool can) {
    struct nk_rect e = Ed_At(ed_obj_fields[f].edit, x, y);
    e.h = e.h ? e.h : ED_OBJ_EDIT_H;
    if (!can) Ed_Grey(true);
    Ed_ObjLabel(ed_obj_fields[f].label, x, y, edo.text[ed_obj_fields[f].text]);
    Ed_PutAt(e);
    nk_flags const flags = can ? NK_EDIT_FIELD | NK_EDIT_SIG_ENTER : NK_EDIT_FIELD | NK_EDIT_READ_ONLY;
    nk_plugin_filter const filter = ed_obj_fields[f].real ? nk_filter_float : nk_filter_decimal;
    ed_op.enter |= (nk_edit_string_zero_terminated(ed.nk, flags, ed_op.text[f], ED_OBJ_NUMBER, filter) &
                    NK_EDIT_COMMITED) != 0;
    if (!can) Ed_FieldMark(FIELD_READONLY), Ed_Grey(false);
}

/* An "of %d" beside a field: its string with the table's value in place of its %d (the data's text is no format). */
static void Ed_ObjInfo(edObjPart_t p, float x, float y, edObjString_t text, uint32_t value) {
    char info[ED_MAX_STRING + ED_OBJ_NUMBER];
    cstring_t const fmt = edo.text[text], at = strstr(fmt, "%d");
    if (at) snprintf(info, sizeof(info), "%.*s%u%s", (int)(at - fmt), fmt, value, at + 2);
    else snprintf(info, sizeof(info), "%s", fmt);
    Ed_ObjLabel(p, x, y, info);
}

/* A drop-down at part p, at least its widest entry wide, greyed while it cannot be used; the entry picked, else -1. */
static int32_t Ed_ObjMenu(edObjPart_t p, float x, float y, cstring_t const *names, uint32_t n, uint32_t chosen,
                          bool can) {
    struct nk_rect r = Ed_At(p, x, y);
    r.w = Ed_ComboWidth(r.w, r.h, names, n);
    if (!can) Ed_Grey(true);
    int32_t const hit = Ed_Combo(r, names, n, chosen);
    if (!can) Ed_Grey(false);
    return can ? hit : -1;
}

/* The name area: the object's icon (TODO: World Editor's doodad icons are its code's; a doodad shows none) and name. */
static void Ed_ObjName(edObjPart_t icon, edObjPart_t name, float x, float y) {
    char id[ED_MAX_STRING];
    edButton_t *b = ed_op.button;
    snprintf(id, sizeof(id), "%.4s", (char const *)&ed_op.rec.unit.id);
    if (b && !b->gl && b->icon[0]) b->gl = ed.re->GetTextureGLName(ed.re->LoadTexture(b->icon));
    if (b && b->gl) Ed_PutAt(Ed_At(icon, x, y)), nk_image(ed.nk, nk_image_id((int)b->gl));
    Ed_ObjLabel(name, x, y, b ? b->text : ed_op.object ? ed_op.object->name : id);
}

/* The owner menu: the Unit palette's owners (the map's players, Neutral Hostile, Neutral Passive), and the record's
 * own owner after them when it is none of theirs, named as the Inspector and the Outliner name it (ed_names.c; the
 * menu showed its bare 0-based number). A start location's owner is its player's: greyed.
 * TODO: World Editor 1.29.2 may let a start location change its player; not compared. */
static void Ed_ObjOwner(float x, float y) {
    cstring_t names[ED_MAX_OWNERS + 1];
    char other[ED_MAX_STRING];
    dooUnit_t *u = &ed_op.rec.unit;
    uint32_t n = 0, chosen = edu.num_owners;
    FOR_LOOP(i, edu.num_owners) {
        names[n++] = edu.owners[i].text;
        chosen = edu.owners[i].value == u->player ? i : chosen;
    }
    if (chosen == edu.num_owners) names[n++] = Ed_OwnerName(u->player, other);
    Ed_ObjLabel(OU_OWNER_LABEL, x, y, edo.text[O_OWNER]);
    int32_t const hit = Ed_ObjMenu(OU_OWNER_MENU, x, y, names, n, chosen, ed_op.kind != W3_UK_START);
    if (hit >= 0 && (uint32_t)hit < edu.num_owners) u->player = edu.owners[hit].value;
}

/* Use Default Attributes and the three attributes beside the facing, hit points, mana and level, at AttArea_Pos from
 * the page, which starts with the owner. */
static void Ed_ObjAttributes(float px, float py) {
    struct nk_rect const area = Ed_At(OU_ATT_AREA, px, py);
    Ed_PutAt(Ed_Box(OU_ATT_CHECK, area.x, area.y, edo.text[O_DEFATTS]));
    nk_checkbox_label(ed.nk, edo.text[O_DEFATTS], &ed_op.defatts);
    FOR_LOOP(i, 3) Ed_ObjField(OF_STR + i, area.x, area.y, !ed_op.defatts);
}

/* Target Acquisition Range: Normal (W3_ACQUIRE_NORMAL) or Camp (W3_ACQUIRE_CAMP); a range of any other value keeps
 * it until one is chosen. */
static void Ed_ObjAcquire(float x, float y) {
    float *acq = &ed_op.rec.unit.acquire;
    edObjPart_t const radios[2] = { OU_ACQ_NORMAL, OU_ACQ_CAMP };
    float const values[2] = { W3_ACQUIRE_NORMAL, W3_ACQUIRE_CAMP };
    Ed_ObjLabel(OU_ACQ_LABEL, x, y, edo.text[O_ACQUIRE]);
    FOR_LOOP(i, 2) {
        cstring_t const text = edo.text[O_AR_NORMAL + i];
        Ed_PutAt(Ed_Box(radios[i], x, y, text));
        if (nk_option_label(ed.nk, text, *acq == values[i])) *acq = values[i];
    }
}

/* Way Gate Active and its destination: a region of war3map.w3r, by its creation number; inactive is W3_NO_INDEX.
 * Without regions the menu shows No regions defined and the gate cannot be made active. */
static void Ed_ObjWaygate(float x, float y) {
    w3rFile_t const *w3r = ed.doc.place[LAYER_REGIONS];
    uint32_t const n = w3r ? MIN(ARRAY_COUNT(w3r->regions), ED_MAX_CHOICES) : 0;
    cstring_t names[ED_MAX_CHOICES];
    uint32_t *gate = &ed_op.rec.unit.waygate, chosen = 0;
    nk_bool on = *gate != (uint32_t)W3_NO_INDEX;
    FOR_LOOP(i, n) {
        names[i] = w3r->regions[i].name ? w3r->regions[i].name : "";
        chosen = w3r->regions[i].index == *gate ? i : chosen;
    }
    if (!n) names[0] = edo.text[O_NOREGIONS];
    if (!n) Ed_Grey(true);
    Ed_PutAt(Ed_Box(OU_WG_ACTIVE, x, y, edo.text[O_WAYGATE]));
    if (nk_checkbox_label(ed.nk, edo.text[O_WAYGATE], &on) && n) *gate = on ? w3r->regions[chosen].index : W3_NO_INDEX;
    if (!n) Ed_Grey(false);
    if (!on) Ed_Grey(true);
    Ed_ObjLabel(OU_WG_LABEL, x, y, edo.text[O_WAYGATE_DEST]);
    if (!on) Ed_Grey(false);
    int32_t const hit = Ed_ObjMenu(OU_WG_MENU, x, y, names, MAX(n, 1), chosen, on && n);
    if (hit >= 0) *gate = w3r->regions[hit].index;
}

/* Custom Color: None (W3_NO_INDEX, the owner's) or one of the players' colours. */
static void Ed_ObjColor(float x, float y) {
    cstring_t names[ED_OBJ_COLORS + 1] = { edo.text[O_NONE] };
    uint32_t *color = &ed_op.rec.unit.color;
    FOR_LOOP(i, ED_OBJ_COLORS) names[i + 1] = edo.text[O_COLOR_00 + i];
    Ed_ObjLabel(OU_COLOR_LABEL, x, y, edo.text[O_COLOR]);
    uint32_t const chosen = *color < ED_OBJ_COLORS ? *color + 1 : 0;
    int32_t const hit = Ed_ObjMenu(OU_COLOR_MENU, x, y, names, ED_OBJ_COLORS + 1, chosen, true);
    if (hit >= 0) *color = hit ? (uint32_t)hit - 1 : (uint32_t)W3_NO_INDEX;
}

/* The variation menu: Doodads.slk's or DestructableData.slk's numVar, numbered from 1.
 * TODO: World Editor 1.29.2's numbering is its code's; not compared. */
static void Ed_ObjVariation(float x, float y) {
    char numbers[ED_OBJ_VARIATIONS][ED_OBJ_NUMBER];
    cstring_t names[ED_OBJ_VARIATIONS];
    uint32_t *var = &ed_op.rec.doodad.variation;
    uint32_t const n = MIN(ed_op.object ? MAX(ed_op.object->row->numVar, 1u) : 1u, ED_OBJ_VARIATIONS);
    FOR_LOOP(i, n) snprintf(numbers[i], ED_OBJ_NUMBER, "%u", i + 1), names[i] = numbers[i];
    Ed_ObjLabel(OD_VAR_LABEL, x, y, edo.text[O_VARIATION]);
    int32_t const hit = Ed_ObjMenu(OD_VAR_MENU, x, y, names, n, MIN(*var, n - 1), n > 1);
    if (hit >= 0) *var = (uint32_t)hit;
}

/* The General page of Unit Properties: its areas top to bottom, each shown for the objects it applies to. */
/* The areas the General page of Unit Properties shows for the record: what the object has. */
static void Ed_UnitAreas(bool shown[OA_COUNT]) {
    w3UnitRow_t const *row = ed_op.row;
    memset(shown, 0, OA_COUNT * sizeof(*shown));
    shown[OA_ROT] = true, shown[OA_OWNER] = ed_op.kind != W3_UK_ITEM; /* the name is over the tabs (Ed_ObjBand) */
    shown[OA_HP] = shown[OA_ACQ] = shown[OA_COLOR] = Ed_Living(), shown[OA_MANA] = row && row->mana;
    shown[OA_LEVEL] = ed_op.kind == W3_UK_HERO, shown[OA_RES] = W3_UnitHas(row, ED_ABIL_GOLD);
    shown[OA_WAYGATE] = W3_UnitHas(row, ED_ABIL_GATE);
}

/* How far the General page runs past Pane_Size: World Editor's areas can sum to more than its pane (a hero's owner,
 * rotation, hit points, mana, level, acquisition and colour: 195 of retail's 170 pixels), so the dialog, its tab frame
 * and its buttons grow by it. TODO: World Editor 1.29.2's growing is its code's; the sum of the shown areas is read as
 * the page's height. */
static float Ed_ObjGrow(edObjPart_t pane_part) {
    bool shown[OA_COUNT] = { 0 };
    float h = 0;
    if (Ed_IsUnit()) Ed_UnitAreas(shown);
    else shown[OA_VAR] = shown[OA_DROT] = shown[OA_SCALE] = true, shown[OA_DHP] = Ed_Destruct();
    FOR_LOOP(a, OA_COUNT) h += shown[a] ? (float)edo.heights[a] : 0;
    return MAX(0, h - (float)edo.parts[pane_part].h);
}

static void Ed_UnitGeneral(float x, float y) {
    w3UnitRow_t const *row = ed_op.row;
    bool const hero = ed_op.kind == W3_UK_HERO, tft = ((unitsFile_t const *)Ed_ObjFile())->subver >= 11;
    bool shown[OA_COUNT];
    Ed_UnitAreas(shown);
    if (hero && tft) Ed_ObjAttributes(x, y);
    FOR_LOOP(a, OA_COLOR + 1) {
        if (!shown[a]) continue;
        switch ((edObjArea_t)a) {
        case OA_OWNER: Ed_ObjOwner(x, y); break;
        case OA_ROT: Ed_ObjField(OF_ROT, x, y, true); break;
        case OA_HP: Ed_ObjField(OF_HP, x, y, true), Ed_ObjInfo(OU_HP_INFO, x, y, O_HPINFO, row ? row->hp : 0); break;
        case OA_MANA: Ed_ObjField(OF_MANA, x, y, true), Ed_ObjInfo(OU_MANA_INFO, x, y, O_MPINFO, row->mana); break;
        case OA_LEVEL:
            Ed_ObjField(OF_LEVEL, x, y, true), Ed_ObjInfo(OU_LEVEL_INFO, x, y, O_LEVELINFO, edo.max_level);
            break;
        case OA_ACQ: Ed_ObjAcquire(x, y); break;
        case OA_RES: Ed_ObjField(OF_GOLD, x, y, true); break;
        case OA_WAYGATE: Ed_ObjWaygate(x, y); break;
        case OA_COLOR: Ed_ObjColor(x, y); break;
        default: break;
        }
        y += (float)edo.heights[a];
    }
}

/* The General page of Doodad Properties: name, variation, facing, scale and, for a destructable, its life in percent
 * of DestructableData.slk's HP. */
static void Ed_DoodadGeneral(float x, float y) {
    bool const destruct = Ed_Destruct();
    Ed_ObjVariation(x, y), y += (float)edo.heights[OA_VAR];
    Ed_ObjField(OF_DROT, x, y, true), y += (float)edo.heights[OA_DROT];
    Ed_ObjLabel(OD_SCALE_LABEL, x, y, edo.text[O_SCALE]);
    FOR_LOOP(i, 3) Ed_ObjField(OF_SX + i, x, y, true);
    y += (float)edo.heights[OA_SCALE];
    if (!destruct) return;
    Ed_ObjField(OF_DHP, x, y, true), Ed_ObjInfo(OD_HP_INFO, x, y, O_DHPINFO, ed_op.object->row->hp);
}

/* Inventory: a row for each of a hero's slots, its button (TODO: World Editor's item chooser is its code's; greyed),
 * the item's icon and name, or None. */
static void Ed_ObjInventory(float x, float y) {
    dooUnit_t const *u = &ed_op.rec.unit;
    struct nk_rect const slots = Ed_At(OU_INV_SLOTS, x, y);
    Ed_ObjLabel(OU_INV_LABEL, x, y, edo.text[O_INVENTORY]);
    FOR_LOOP(s, ED_OBJ_INV) {
        char slot[ED_MAX_STRING + ED_OBJ_NUMBER];
        float const ry = slots.y + (float)(s * (uint32_t)edo.heights[OA_INV_ROW]);
        edButton_t *item = NULL;
        FOR_EACH_ARRAY(dooInventory_t, it, u->items)
            if (it->slot == s) FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == it->id) item = &o->b;
        snprintf(slot, sizeof(slot), "%s %u", edo.text[O_INVSLOT], s + 1);
        Ed_PutAt(Ed_At(OU_INV_BUTTON, slots.x, ry));
        Ed_Grey(true);
        nk_button_label(ed.nk, slot);
        Ed_Grey(false);
        if (item && !item->gl && item->icon[0]) item->gl = ed.re->GetTextureGLName(ed.re->LoadTexture(item->icon));
        if (item && item->gl) Ed_PutAt(Ed_At(OU_INV_IMAGE, slots.x, ry)), nk_image(ed.nk, nk_image_id((int)item->gl));
        Ed_ObjLabel(OU_INV_NAME, slots.x, ry, item ? item->text : edo.text[O_NONE]);
    }
}

/* Items Dropped On Death: none (no table, no sets), an item table of war3map.w3i (Use Item Table From Map, which
 * only files with the table's number have; Edit Map Item Tables opens Advanced > Item Tables over the dialog), or the
 * record's own sets (Use Custom Item Table), edited as an item table at DropTable ([ItemTable]'s list and buttons with
 * the dialog's own texts). A table number war3map.w3i no longer has (Item Tables deleted it) becomes its first. */
static void Ed_ObjDrops(float x, float y) {
    bool const u = Ed_IsUnit();
    edObjPart_t const check = u ? OU_DROP_CHECK : OD_DROP_CHECK, type = u ? OU_DROP_TYPE : OD_DROP_TYPE;
    edObjPart_t const label = u ? OU_DROP_TABLE_LABEL : OD_DROP_TABLE_LABEL;
    edObjPart_t const menu = u ? OU_DROP_TABLE_MENU : OD_DROP_TABLE_MENU, edit = u ? OU_DROP_EDIT : OD_DROP_EDIT;
    w3iFile_t const *w3i = ed.doc.w3i;
    uint32_t const ntab = w3i && Ed_HasTableField() ? MIN(ARRAY_COUNT(w3i->itemTables), ED_MAX_CHOICES) : 0;
    uint32_t *table = Ed_DropTable(), chosen = 0;
    cstring_t names[ED_MAX_CHOICES], types[2] = { edo.text[O_DROPS_FROMMAP], edo.text[O_DROPS_CUSTOM] };
    nk_bool on = (Ed_HasTableField() && *table != (uint32_t)W3_NO_INDEX) || ed_op.custom;
    bool found = false;
    FOR_LOOP(i, ntab) {
        names[i] = w3i->itemTables[i].name ? w3i->itemTables[i].name : "";
        if (w3i->itemTables[i].number == *table) chosen = i, found = true;
    }
    if (on && !ed_op.custom && ntab && !found) *table = w3i->itemTables[0].number;
    Ed_PutAt(Ed_Box(check, x, y, edo.text[O_DROPS]));
    if (nk_checkbox_label(ed.nk, edo.text[O_DROPS], &on)) {
        if (Ed_HasTableField()) *table = on && ntab ? w3i->itemTables[0].number : (uint32_t)W3_NO_INDEX;
        ed_op.custom = on && !ntab;
        if (!on) Ed_ClearDrops();
    }
    int32_t const kind = Ed_ObjMenu(type, x, y, types, 2, ed_op.custom, on && ntab);
    if (kind >= 0 && (bool)kind != ed_op.custom) {
        ed_op.custom = kind == 1;
        *table = ed_op.custom || !Ed_HasTableField() ? (uint32_t)W3_NO_INDEX : w3i->itemTables[0].number;
        if (!ed_op.custom) Ed_ClearDrops();
    }
    if (on && ed_op.custom) {
        edItemList_t const list = { &ed_op.sets, &ed_op.srow, &ed_op.sitem,
                                    { edo.text[O_DROPS_NEWSET], edo.text[O_DROPS_DELSET], edo.text[O_DROPS_NEWITEM],
                                      edo.text[O_DROPS_DELITEM], edo.text[O_DROPS_EDITITEM] }, edo.text[O_DROPS_SET] };
        return Ed_TbItemList(Ed_At(u ? OU_DROP_LIST : OD_DROP_LIST, x, y), &list);
    }
    if (!on) Ed_Grey(true);
    Ed_ObjLabel(label, x, y, edo.text[O_DROPS_TABLE]);
    if (!on) Ed_Grey(false);
    if (!ntab) names[0] = edo.text[O_DROPS_NOTABLES];
    int32_t const hit = Ed_ObjMenu(menu, x, y, names, MAX(ntab, 1), chosen, on && ntab);
    if (hit >= 0) *table = w3i->itemTables[hit].number;
    struct nk_rect r = Ed_At(edit, x, y);
    r.w = MAX(r.w, Ed_TextWidth(edo.text[O_DROPS_EDIT]) + ED_BUTTON_TEXT_PAD);
    if (Ed_SCButton(r, edo.text[O_DROPS_EDIT], on && Ed_CanItemTables())) Ed_ItemTablesOver();
}

/* The pages this object has, in World Editor's order. */
static uint32_t Ed_ObjTabs(edObjTab_t *tabs) {
    uint32_t n = 0;
    bool const inv = ed_op.kind == W3_UK_HERO || W3_UnitHas(ed_op.row, ED_ABIL_INV);
    bool const destruct = ed_op.object && ed_op.object->table == W3_PLACE_DESTRUCTS;
    tabs[n++] = OT_GENERAL;
    if (Ed_IsUnit() ? Ed_Living() && inv : false) tabs[n++] = OT_INVENTORY;
    if (Ed_IsUnit() ? Ed_Living() : destruct && Ed_HasTableField()) tabs[n++] = OT_DROPS;
    return n;
}

/* The page tabs along Tabs_Pos, each its text's width and ED_OBJ_TAB_PAD each side wide, and the frame of Tabs_Size
 * around the page (as the Map Properties dialog's). */
static void Ed_ObjTabStrip(edObjPart_t tabs_part, edObjPart_t pane_part, float grow) {
    edObjTab_t tabs[OT_COUNT];
    uint32_t const n = Ed_ObjTabs(tabs);
    edObjString_t const names[OT_COUNT] = { Ed_IsUnit() ? O_TAB_GENERAL : O_DTAB_GENERAL, O_TAB_INVENTORY,
                                            Ed_IsUnit() ? O_TAB_DROPS : O_DTAB_DROPS };
    struct nk_rect const t = Ed_At(tabs_part, 0, 0), pane = Ed_At(pane_part, 0, 0);
    struct nk_rect const frame = nk_rect(t.x, pane.y, t.w, t.y + t.h + grow - pane.y);
    float x = t.x;
    nk_stroke_rect(nk_window_get_canvas(ed.nk), nk_layout_space_rect_to_screen(ed.nk, frame), 0, 1,
                   ed.nk->style.window.border_color);
    FOR_LOOP(i, n) {
        cstring_t const text = edo.text[names[tabs[i]]];
        float const w = Ed_TextWidth(text) + 2 * ED_OBJ_TAB_PAD;
        Ed_Put(x, t.y, w, pane.y - t.y);
        if (nk_select_label(ed.nk, text, NK_TEXT_CENTERED, ed_op.tab == tabs[i])) ed_op.tab = tabs[i];
        x += w;
    }
}

/* The name area in the band over the tabs, on every page: Tabs_Pos leaves the band (50 pixels in retail) and the name
 * area (NameAreaH, 36) fits it, which a page starting with the owner needs for AttArea_Pos (200, 25) to put the
 * attributes beside the facing and the hit points, as its comment says, and for a unit's areas to fit Pane_Size.
 * Drawn as the page's first area it left the band empty and the attributes' checkbox under the owner menu (issues
 * #1464, #1465). TODO: World Editor 1.29.2 places it by its code; it is put at Pane_Pos's x, centred in the band. */
static void Ed_ObjBand(bool unit) {
    float const tabs = Ed_At(unit ? OU_TABS : OD_TABS, 0, 0).y, x = Ed_At(unit ? OU_PANE : OD_PANE, 0, 0).x;
    float const h = (float)edo.heights[unit ? OA_NAME : OA_DNAME];
    Ed_ObjName(unit ? OU_ICON : OD_ICON, unit ? OU_NAME : OD_NAME, x, MAX(0, (tabs - h) / 2));
}

/* The dialog, a frame of it: the tabs, the page, OK (or Enter in a field) and Cancel. The press that opened it (a
 * double-click in the viewport, a menu item) is the viewport's or the menu's: Nuklear would count it, and its release,
 * as a click on whatever of the dialog lies under it, so the dialog takes no click until that button is let go. */
void Ed_ObjPropsFrame(void) {
    struct nk_mouse_button *left = &ed.nk->input.mouse.buttons[NK_BUTTON_LEFT];
    if (edtb.sub != TBS_NONE) return Ed_TbSubFrame(); /* the item chooser of New Item and Edit Item */
    if (ed_op.mute) left->clicked = 0, ed_op.mute = left->down;
    bool const u = Ed_IsUnit();
    edRect_t const *dlg = &edo.parts[u ? OU_DLG : OD_DLG];
    struct nk_rect const pane = Ed_At(u ? OU_PANE : OD_PANE, 0, 0);
    float const grow = Ed_ObjGrow(u ? OU_PANE : OD_PANE); /* every page: the dialog keeps its size */
    float const w = (float)dlg->w, h = (float)dlg->h + grow;
    bool const shown = Ed_DialogBegin("objprops", edo.text[u ? O_UNITPROPS : O_DOODPROPS], w, h);
    if (shown) {
        ed_op.enter = false;
        Ed_ObjBand(u);
        Ed_ObjTabStrip(u ? OU_TABS : OD_TABS, u ? OU_PANE : OD_PANE, grow);
        if (ed_op.tab == OT_INVENTORY) Ed_ObjInventory(pane.x, pane.y);
        else if (ed_op.tab == OT_DROPS) Ed_ObjDrops(pane.x, pane.y);
        else if (u) Ed_UnitGeneral(pane.x, pane.y);
        else Ed_DoodadGeneral(pane.x, pane.y);
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0 || ed_op.enter) Ed_ObjOK();
        else if (hit == 1) Ed_ObjClose();
    }
    Ed_DialogEnd(shown);
}
