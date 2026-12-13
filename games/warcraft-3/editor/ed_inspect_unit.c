/*
 * ed_inspect_unit.c - the Inspector of a placed unit or doodad (ed_inspector.h, docs/editor/inspector.md). It opens
 * with the type's header, as Unity's Inspector and Unreal's Details do: icon, the palette's name, the id, and World
 * Editor's "Edit %s", which opens the Object Editor on the type. A unit's owner is a drop-down of World Editor's player
 * names in their colours (ed_names.c); Hit Points and Mana show the unit's own value with a Default toggle where
 * war3mapUnits.doo keeps W3_UNIT_OWN; Level shows for a hero and Gold Amount for a gold mine, as Unit Properties shows
 * them and with its labels; Items Dropped lists what it drops by name (ed_drops.c). Every change is a full W3_CopyRecord copy committed through Ed_Modify: one edit, which undo
 * takes back whole and which keeps models, pathing and shadows consistent.
 */
#include "ed_inspector.h"
#include "ed_drops.h"
#include "ed_names.h"
#include "ed_object.h"
#include "ed_objprops.h"
#include "ed_viewsel.h"
#include <stdio.h>
#include <string.h>

#define ED_MANA_MAX 100000  // mana points; the Inspector's bound, past any UnitBalance.slk manaN
#define ED_GOLD_MAX 1000000 // gold; the Inspector's bound, 80 times a 1.29.2 melee mine's 12500

/* A field war3mapUnits.doo may leave to the unit's own (W3_UNIT_OWN): its label, the unit's own value, the limits and
 * the drag step. */
typedef struct {
    cstring_t label;
    int32_t own, min, max, step;
} edOwnField_t;

/* The inspected object's type for the header: its palette button (NULL without an icon), its name, its id and the
 * Object Editor's kind for it (W3O_KINDS: none lists it). */
typedef struct {
    edButton_t *b;
    cstring_t name;
    uint32_t id;
    w3ObjKind_t kind;
} edInspType_t;

static struct { bool xform, props, drops; } edi_p = { true, true, true }; /* the sections' disclosure, kept across selections */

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

/* The Object Editor on the tab of kind with the type of id chosen, its tree opened down to it and scrolled to it, as
 * the Object Editor's Find does. */
static void Ed_EditType(w3ObjKind_t kind, uint32_t id) {
    Ed_ObjOpen();
    Ed_ObjTab(kind);
    FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (edoe.objs[i].id == id) Ed_ObjSelect((int32_t)i), Ed_ObjReveal();
}

/* The header: the type's icon (loaded when first shown), its name and id, then World Editor's "Edit %s" with the name
 * while the Object Editor can open and lists the type's kind (W3O_KINDS: none, as for the start location). */
static void Ed_InspHeader(struct nk_context *nk, edInspType_t const *t) {
    char sub[8], edit[ED_MAX_STRING];
    edButton_t *b = t->b;
    if (b && !b->gl && b->icon[0]) b->gl = ed.re->GetTextureGLName(ed.re->LoadTexture(b->icon));
    snprintf(sub, sizeof(sub), "%.4s", (char const *)&t->id);
    Edp_InspectHeader(nk, &(edpHeader_t){ .image = b ? (int)b->gl : 0, .title = t->name, .sub = sub });
    if (t->kind == W3O_KINDS || !Ed_ObjCan()) return;
    Ed_ObjFill(edit, sizeof(edit), Ed_NameText(EN_EDIT), t->name);
    nk_layout_row_dynamic(nk, 26.0f, 1);
    if (nk_button_label(nk, edit)) Ed_EditType(t->kind, t->id);
}

/* The owner drop-down: the Unit palette's owners in their colours and the record's own owner after them when it is
 * none of theirs, as the properties dialog lists them. A start location's owner is its player's (greyed); an item has
 * none, as Unit Properties shows none. */
static bool Ed_InspOwner(struct nk_context *nk, dooUnit_t *u, w3UnitKind_t kind) {
    cstring_t names[ED_MAX_OWNERS + 1];
    struct nk_color colors[ED_MAX_OWNERS + 1];
    char other[ED_MAX_STRING];
    int n = 0, chosen = -1;
    if (kind == W3_UK_ITEM) return false;
    FOR_LOOP(i, edu.num_owners) {
        chosen = edu.owners[i].value == u->player ? n : chosen;
        colors[n] = Ed_OwnerColor(edu.owners[i].value), names[n++] = edu.owners[i].text;
    }
    if (chosen < 0) chosen = n, colors[n] = Ed_OwnerColor(u->player), names[n++] = Ed_OwnerName(u->player, other);
    int hit = chosen;
    edpSwatches_t const c = { edo.text[O_OWNER], names, colors, n, kind == W3_UK_START };
    if (!Edp_PropSwatches(nk, &c, &hit) || hit >= (int)edu.num_owners) return false;
    u->player = edu.owners[hit].value;
    return true;
}

/* A field left to the unit's own shows that value with Default on; Default off stores the value shown, Default on
 * stores W3_UNIT_OWN again. */
static bool Ed_InspOwn(struct nk_context *nk, edOwnField_t const *f, int32_t *field) {
    bool def = *field == W3_UNIT_OWN;
    int32_t v = def ? f->own : *field;
    edpIntDefault_t const row = { f->label, Ed_NameText(EN_DEFAULT), f->step, f->min, f->max };
    if (!Edp_PropIntDefault(nk, &row, &v, &def)) return false;
    *field = def ? W3_UNIT_OWN : v;
    return true;
}

/* Focus and the properties dialog, under every placed object's sections. */
static void Ed_InspFooter(struct nk_context *nk) {
    Edp_Separator(nk);
    nk_layout_row_dynamic(nk, 26.0f, 2);
    if (nk_button_label(nk, "Focus")) Ed_CmdViewSelection();
    if (Ed_HasObjectProps() && Edp_ButtonAccent(nk, "Properties...")) Ed_CmdObjectProps();
}

/* The unit's sections: what Unit Properties shows for its kind and row (a custom unit's base's row: TODO: the map's
 * object data may give it other abilities and mana, which are not read here). */
void Ed_InspectUnit(struct nk_context *nk, uint32_t idx) {
    unitsFile_t const *f = ed.doc.place[LAYER_UNITS];
    if (!f || idx >= ARRAY_COUNT(f->units)) return;
    dooUnit_t const *orig = &f->units[idx];
    dooUnit_t u = *orig;
    edUnitObj_t *o = Ed_UnitObjOf(u.id);
    w3UnitKind_t const kind = o ? o->kind : W3_UK_UNIT;
    w3UnitRow_t const *row = kind <= W3_UK_HERO ? W3_UnitRow(&edu.tables, o && o->base ? o->base : u.id) : NULL;
    char id[8];
    snprintf(id, sizeof(id), "%.4s", (char const *)&u.id);
    w3ObjKind_t const tab = kind == W3_UK_START ? W3O_KINDS : kind == W3_UK_ITEM ? W3O_ITEMS : W3O_UNITS;
    Ed_InspHeader(nk, &(edInspType_t){ o ? &o->b : NULL, o ? o->b.text : id, u.id, tab });
    bool changed = false;
    if (Edp_Section(nk, "Transform", &edi_p.xform)) {
        changed |= Edp_PropFloat(nk, "Pos X", &u.pos[0], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Y", &u.pos[1], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Z", &u.pos[2], 8.0f, -4096.0f, 8192.0f);
        float deg = u.angle * ED_RAD2DEG;
        if (Edp_PropFloat(nk, edo.text[O_ROTATION], &deg, 5.0f, -360.0f, 360.0f))
            u.angle = deg * ED_DEG2RAD, changed = true;
    }
    if (Edp_Section(nk, edo.text[O_UNITPROPS], &edi_p.props)) {
        int32_t lvl = (int32_t)u.level, gold = (int32_t)u.gold;
        int32_t const top = (int32_t)MAX(edo.max_level, 1u);
        edOwnField_t const hp = { edo.text[O_HITPOINTS], W3_UNIT_FULL, 1, W3_UNIT_FULL, 5 };
        edOwnField_t const mp = { edo.text[O_MANA], row ? (int32_t)row->mana : 0, 0, ED_MANA_MAX, 10 };
        changed |= Ed_InspOwner(nk, &u, kind);
        if (kind <= W3_UK_HERO) changed |= Ed_InspOwn(nk, &hp, &u.life);
        if (row && row->mana) changed |= Ed_InspOwn(nk, &mp, &u.mana);
        if (kind == W3_UK_HERO && Edp_PropInt(nk, edo.text[O_LEVEL], &lvl, 1, 1, top))
            u.level = (uint32_t)lvl, changed = true;
        if (W3_UnitHas(row, ED_ABIL_GOLD) && Edp_PropInt(nk, edo.text[O_GOLD], &gold, 500, 0, ED_GOLD_MAX))
            u.gold = (uint32_t)gold, changed = true;
    }
    /* drawn before the commit, which frees the record's sets */
    edDropSrc_t const drops = { f->subver >= 11 ? u.dropTable : (uint32_t)W3_NO_INDEX, u.drops, ARRAY_COUNT(u.drops) };
    if (kind <= W3_UK_HERO) Ed_InspectDrops(nk, &drops, &edi_p.drops); /* the properties dialog's living kinds */
    if (changed) Ed_CommitUnit(idx, orig, &u);
    Ed_InspFooter(nk);
}

/* The doodad's sections: variation numbered from 1, as the properties dialog's menu numbers it, and life for a
 * destructable alone, as Doodad Properties shows it. */
void Ed_InspectDoodad(struct nk_context *nk, uint32_t idx) {
    dooFile_t const *f = ed.doc.place[LAYER_DOODADS];
    if (!f || idx >= ARRAY_COUNT(f->doodads)) return;
    dooDoodad_t const *orig = &f->doodads[idx];
    dooDoodad_t d = *orig;
    edObject_t const *o = Ed_DoodadObjOf(d.id);
    bool const dest = o && o->table == W3_PLACE_DESTRUCTS;
    char id[8];
    snprintf(id, sizeof(id), "%.4s", (char const *)&d.id);
    Ed_InspHeader(nk, &(edInspType_t){ NULL, o ? o->name : id, d.id, !o ? W3O_KINDS : dest ? W3O_DESTS : W3O_DOODADS });
    bool changed = false;
    if (Edp_Section(nk, "Transform", &edi_p.xform)) {
        changed |= Edp_PropFloat(nk, "Pos X", &d.pos[0], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Y", &d.pos[1], 16.0f, -65536.0f, 65536.0f);
        changed |= Edp_PropFloat(nk, "Pos Z", &d.pos[2], 8.0f, -4096.0f, 8192.0f);
        float deg = d.angle * ED_RAD2DEG;
        if (Edp_PropFloat(nk, edo.text[O_DROTATION], &deg, 5.0f, -360.0f, 360.0f))
            d.angle = deg * ED_DEG2RAD, changed = true;
        changed |= Edp_PropFloat(nk, "Scale X", &d.scale[0], 0.05f, 0.05f, 20.0f);
        changed |= Edp_PropFloat(nk, "Scale Y", &d.scale[1], 0.05f, 0.05f, 20.0f);
        changed |= Edp_PropFloat(nk, "Scale Z", &d.scale[2], 0.05f, 0.05f, 20.0f);
    }
    if (Edp_Section(nk, edo.text[O_DOODPROPS], &edi_p.props)) {
        int32_t var = (int32_t)d.variation + 1, life = (int32_t)d.life;
        int32_t const vars = o ? (int32_t)MAX(o->row->numVar, 1u) : 1;
        if (Edp_PropInt(nk, edo.text[O_VARIATION], &var, 1, 1, MAX(vars, var)))
            d.variation = (uint32_t)(var - 1), changed = true;
        if (dest && Edp_PropInt(nk, edo.text[O_DLIFE], &life, 5, 0, W3_UNIT_FULL))
            d.life = (uint8_t)life, changed = true;
    }
    edDropSrc_t const drops = { f->version >= 8 ? d.dropTable : (uint32_t)W3_NO_INDEX, d.drops, ARRAY_COUNT(d.drops) };
    if (dest) Ed_InspectDrops(nk, &drops, &edi_p.drops); /* a destructable alone drops, as Doodad Properties shows */
    if (changed) Ed_CommitDoodad(idx, orig, &d);
    Ed_InspFooter(nk);
}
