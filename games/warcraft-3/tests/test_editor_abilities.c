/*
 * test_editor_abilities.c - the Object Editor's Abilities and Buffs/Effects tabs (games/warcraft-3/editor/ed_object.c,
 * games/warcraft-3/common/w3_objects.c, docs/editor/abilities.md) with test_editor.h's hand, on the pathing maps
 * Maps\Editor\Pathing.w3m and .w3x (tools/wc3fixturegen.py generate_pathing: war3map.w3a changes AXhb's name, its
 * second level's mana cost and its first level's Data A, and has the custom A000, AXhh with five levels and a fifth
 * level's Data A, and A001; The Frozen Throne's map has war3map.w3h too, BXhb's tooltip and the custom B000). The
 * fixture data (resources-src/EditorData) differs per edition and from retail:
 *   - Units\AbilityMetaData.slk: the fields every ability has (alev 1 to 20, TFT 30; atp1 and aub1 a value per level
 *     of a profile list, not an item's; aret and arlv a hero's; acas not AXor's, by notSpecific) and the abilities'
 *     own (useSpecific): Xhb1 and Xhb2 are AXhb's Data A and Data B, Xhb2 AXit's too, Xhh1 AXhh's Data A, Xhhu its
 *     UnitID, Xor6 AXor's own Cast, Hhb1 the game fixtures' AHhb's Data A;
 *   - Units\AbilityData.slk: AXhb (unit, human, 3 levels), AXhh (hero), AXhx (useInEditor 0), AXor, AXcr (code AXhb,
 *     2 levels), AXit (item), AXtf (version 1) and AHhb, with numbers one more in The Frozen Throne's and "-" cells;
 *   - Units\AbilityBuffData.slk and AbilityBuffMetaData.slk: BXhb, BXhh (a hero's), XXhb (an effect), BXit, BXhx
 *     (useInEditor 0), BXtf (version 1); EditorName, Bufftip, isEffect, Missilespeed;
 *   - the profile files' Tip one value short of AXhb's levels, its Ubertip quoted with a comma of its own, and
 *     every string tagged with its edition.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TA_TEXTS 8 // edition texts TA_T keeps at once: a step names at most this many
#define TA_ID(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TA_AXHB TA_ID('A', 'X', 'h', 'b') /* the unit ability of three levels, the base of the edits */
#define TA_AXHH TA_ID('A', 'X', 'h', 'h') /* the hero ability, the base of the map's custom A000 */
#define TA_XXHB TA_ID('X', 'X', 'h', 'b') /* the effect, the base of the custom buff */
#define TA_ANAM TA_ID('a', 'n', 'a', 'm') /* Name */
#define TA_ALEV TA_ID('a', 'l', 'e', 'v') /* Levels */
#define TA_AMCS TA_ID('a', 'm', 'c', 's') /* Mana Cost, a value per level */
#define TA_XHB1 TA_ID('X', 'h', 'b', '1') /* AXhb's Data A */
#define TA_XHB2 TA_ID('X', 'h', 'b', '2') /* AXhb's Data B */
#define TA_XHH1 TA_ID('X', 'h', 'h', '1') /* AXhh's Data A */
#define TA_FNAM TA_ID('f', 'n', 'a', 'm') /* a buff's EditorName */
#define TA_NAME "Wellen-Heilung"          /* the custom ability's name */
#define TA_BUFF "Wellen-Zauber"           /* the custom buff's */
#define TA_NEW TA_ID('A', '0', '0', '2')  /* the new custom ability: the maps' own A000 and A001 come first */
#define TA_TYPED 12 // bytes typed a step: Nuklear takes at most NK_INPUT_MAX - 1 (15) a frame

/* The edition a test runs in: its fs_expansion, the letter its strings end in, the pathing map and where the tests
 * save, the new custom buff's id (The Frozen Throne's map has B000), and the numbers of its tables as the list shows
 * them: AXhb's mana cost at level 1, its Data A at level 2 and 3, AXhh's required level, AXor's cooldown. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved, edited, buffed;
    uint32_t buff;
    cstring_t mana, heal2, heal3, hero, cool;
} const ta_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Abilities.w3m", "Maps\\Doc\\Abled.w3m", "Maps\\Doc\\Buffed.w3m",
      TA_ID('B', '0', '0', '0'), "5", "200", "300", "2", "30.00" },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Abilities.w3x", "Maps\\Doc\\Abled.w3x", "Maps\\Doc\\Buffed.w3x",
      TA_ID('B', '0', '0', '1'), "6", "210", "310", "3", "31.00" },
};

static uint32_t ta_ed;     /* the edition of the running test */
static uint32_t ta_click;  /* the next click of the running walk */
static SDL_Keycode ta_way; /* TA_Seek's key: Up or Down, the other one once the list ends */
static int32_t ta_was[2];  /* TA_Seek: the row before its last key */
static uint32_t ta_typed;  /* TA_Type: the bytes typed so far */

static cstring_t TA_T(cstring_t text) {
    static char out[TA_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, ta_editions[ta_ed].tag, out[next++ % TA_TEXTS], ED_MAX_STRING);
}

static bool TA_Walk(cstring_t const *walk) {
    if (!walk[ta_click]) return true;
    if (TE_Click(TA_T(walk[ta_click]))) ta_click++;
    return false;
}

/* A text longer than a frame takes, TA_TYPED bytes a step; true once it is all typed. */
static bool TA_Type(cstring_t text) {
    char part[TA_TYPED + 1];
    if (ta_typed >= strlen(text)) return ta_typed = 0, true;
    snprintf(part, sizeof(part), "%s", text + ta_typed);
    ta_typed += (uint32_t)strlen(part);
    TE_Type(part);
    return false;
}

static edObj_t const *TA_Sel(void) { return edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL; }

/* An object of the open tab's tree by its id; NULL when the tree does not list it. */
static edObj_t const *TA_Obj(uint32_t id) {
    FOR_EACH_ARRAY(edObj_t, o, edoe.objs) if (o->id == id) return o;
    return NULL;
}

/* Whether an object of the open tab has a field, named label in the list at a level and showing value. */
static bool TA_Row(uint32_t obj, uint32_t id, uint32_t level, cstring_t label, cstring_t value) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    w3ObjField_t const *f = W3_ObjField(d, id);
    edObj_t const *o = TA_Obj(obj);
    char name[3 * ED_MAX_STRING], raw[W3O_MAX_VALUE] = "", shown[W3O_MAX_VALUE];
    if (!f || !o || !Ed_ObjFieldShown(o, f)) return false;
    Ed_ObjLabel((uint32_t)(f - d->fields), level, name, sizeof(name));
    Ed_ObjValue(o, f, level, raw, sizeof(raw));
    Ed_ObjShown(f, raw, shown, sizeof(shown));
    if (strcmp(name, TA_T(label)) || strcmp(shown, TA_T(value)))
        fprintf(stderr, "TA_Row %.4s %.4s:%u is \"%s\" = \"%s\"\n", (char const *)&obj, (char const *)&id,
                (unsigned)level, name, shown);
    return !strcmp(name, TA_T(label)) && !strcmp(shown, TA_T(value));
}

/* Whether an object's list has a field at all: an ability shows its own Data fields and no other's. */
static bool TA_Has(uint32_t obj, uint32_t id) {
    w3ObjField_t const *f = W3_ObjField(&edoe.data[edoe.tab], id);
    return f && TA_Obj(obj) && Ed_ObjFieldShown(TA_Obj(obj), f);
}

/* The rows an object's list has: each field it shows once, a leveled one once per level; 0 when a label is a key
 * World Editor's strings lack. */
static uint32_t TA_Rows(uint32_t obj) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    edObj_t const *o = TA_Obj(obj);
    uint32_t n = 0;
    FOR_LOOP(f, o ? ARRAY_COUNT(d->fields) : 0) {
        bool const leveled = W3_ObjLeveled(d, &d->fields[f]);
        char label[3 * ED_MAX_STRING];
        if (!Ed_ObjFieldShown(o, &d->fields[f])) continue;
        Ed_ObjLabel(f, leveled ? 1 : 0, label, sizeof(label));
        if (strstr(label, "WESTRING_") || strstr(label, "%s")) return 0;
        n += leveled ? Ed_ObjLevels(o) : 1;
    }
    return n;
}

/* The names of the tree's nodes above an object, as "race/class". */
static cstring_t TA_Path(uint32_t obj) {
    static char out[2 * ED_MAX_STRING + 2];
    char race[ED_MAX_STRING] = "", kind[ED_MAX_STRING] = "";
    edObj_t const *o = TA_Obj(obj);
    if (o && o->depth > 0) Ed_ObjNode(o, 1, race, sizeof(race));
    if (o && o->depth > 1) Ed_ObjNode(o, 2, kind, sizeof(kind));
    snprintf(out, sizeof(out), "%s/%s", race, kind);
    return out;
}

/* Up and Down along the field list until a field's row at a level is the chosen one: one key a step. */
static bool TA_Seek(uint32_t id, uint32_t level) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    if (edoe.field >= 0 && d->fields[edoe.field].id == id && edoe.level == level) return true;
    if (edoe.field == ta_was[0] && (int32_t)edoe.level == ta_was[1] && edoe.field >= 0)
        ta_way = ta_way == SDLK_UP ? SDLK_DOWN : SDLK_UP;
    ta_was[0] = edoe.field, ta_was[1] = (int32_t)edoe.level;
    TE_Key(ta_way, 0);
    return false;
}

static objFile_t const *TA_File(cstring_t name) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, name);
    return f ? f->data : NULL;
}

static objMod_t const *TA_Mod(uint32_t field, uint32_t level) {
    objFile_t const *a = TA_File("war3map.w3a");
    return a ? W3_ObjMod(W3_ObjRecord(a, TA_NEW), field, level) : NULL;
}

/* The Abilities tab in each edition by mouse: its tree lists the abilities World Editor shows (useInEditor) under
 * their race and below it under Units, Heroes or Items (the table's sort column); the list shows each field the
 * metadata gives the ability by its World Editor name: a leveled one once for each of the ability's levels with the
 * level before it, a hero's and an item's only for those, and of the Data fields the ability's own, by its id or by
 * its code. The values are the tables', the profile lists' and the map's war3map.w3a. */
static cstring_t const ta_heal[] = { "Modul-#", "Objekt-Editor-#", "Fähigkeiten-Typ-#", "Standard-Fähigkeiten-#",
                                     "Menschen-#", "Einheiten-#", "Karten-Heilen-#", NULL };
static cstring_t const ta_light[] = { "Helden-#", "Heiliges Licht-#", NULL };

static void TA_CheckHeal(void) {
    T_EQ(TA_Rows(TA_AXHB), 34u); /* 10 with one value and 8 for each of 3 levels */
    T_EQ(Ed_ObjLevels(TA_Sel()), 3u);
    T_ASSERT(TA_Row(TA_AXHB, TA_ANAM, 0, "Text-# - Name-#", "Karten-Heilen-#")); /* the map's */
    T_ASSERT(TA_Row(TA_AXHB, TA_ALEV, 0, "Werte-# - Ränge-#", "3"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 'h', 'e', 'r'), 0, "Werte-# - Helden-Fähigkeit-#", "Falsch-#"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 'r', 'a', 'c'), 0, "Werte-# - Volk-#", "Menschen-#"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 'b', 'p', 'y'), 0, "Grafik-# - Knopfposition Y-#", "2"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 'h', 'k', 'y'), 0, "Text-# - Hotkey-#", "E"));
    T_ASSERT(TA_Row(TA_AXHB, TA_AMCS, 1, "Rang 1-# - Werte-# - Manakosten-#", ta_editions[ta_ed].mana));
    T_ASSERT(TA_Row(TA_AXHB, TA_AMCS, 2, "Rang 2-# - Werte-# - Manakosten-#", "33")); /* the map's */
    T_ASSERT(TA_Row(TA_AXHB, TA_XHB1, 1, "Rang 1-# - Daten-# - Geheilte Trefferpunkte-#", "123")); /* the map's */
    T_ASSERT(TA_Row(TA_AXHB, TA_XHB1, 2, "Rang 2-# - Daten-# - Geheilte Trefferpunkte-#", ta_editions[ta_ed].heal2));
    T_ASSERT(TA_Row(TA_AXHB, TA_XHB2, 3, "Rang 3-# - Daten-# - Heilanteil-#", "0.75"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 'c', 'd', 'n'), 2, "Rang 2-# - Werte-# - Abklingzeit-#", "7.00"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 'b', 'u', 'f'), 1, "Rang 1-# - Werte-# - Zauberverstärker-#", "BXhb"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 't', 'p', '1'), 2, "Rang 2-# - Text-# - Tooltip-#", "Heilen [Stufe 2]-#"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 't', 'p', '1'), 3, "Rang 3-# - Text-# - Tooltip-#", "Heilen [Stufe 2]-#"));
    T_ASSERT(TA_Row(TA_AXHB, TA_ID('a', 'u', 'b', '1'), 1, "Rang 1-# - Text-# - Tooltip erweitert-#",
                    "Heilt, ein wenig-#"));
    T_ASSERT(Ed_ObjModified(TA_Sel(), W3_ObjField(&edoe.data[W3O_ABILITIES], TA_AMCS), 2));
    T_ASSERT(!Ed_ObjModified(TA_Sel(), W3_ObjField(&edoe.data[W3O_ABILITIES], TA_AMCS), 1));
    /* Not its own: a hero's fields, and the Data fields of other abilities. */
    T_ASSERT(!TA_Has(TA_AXHB, TA_ID('a', 'r', 'e', 't')) && !TA_Has(TA_AXHB, TA_ID('a', 'r', 'l', 'v')));
    T_ASSERT(!TA_Has(TA_AXHB, TA_XHH1) && !TA_Has(TA_AXHB, TA_ID('X', 'o', 'r', '6')));
    T_ASSERT(TA_Has(TA_AXHB, TA_ID('a', 'c', 'a', 's')));
}

/* The other abilities' lists, read without choosing them. */
static void TA_CheckOthers(void) {
    uint32_t const axor = TA_ID('A', 'X', 'o', 'r'), axcr = TA_ID('A', 'X', 'c', 'r'), axit = TA_ID('A', 'X', 'i', 't');
    /* AXor: Cast is not its field (notSpecific) but its own Xor6, the same cells; "-" is no number: 0. */
    T_EQ(TA_Rows(axor), 17u);
    T_ASSERT(!TA_Has(axor, TA_ID('a', 'c', 'a', 's')));
    T_ASSERT(TA_Row(axor, TA_ID('X', 'o', 'r', '6'), 1, "Rang 1-# - Daten-# - Rausch-Wirkzeit-#", "0.00"));
    T_ASSERT(TA_Row(axor, TA_AMCS, 1, "Rang 1-# - Werte-# - Manakosten-#", "0"));
    T_ASSERT(TA_Row(axor, TA_ID('a', 'c', 'd', 'n'), 1, "Rang 1-# - Werte-# - Abklingzeit-#", ta_editions[ta_ed].cool));
    /* AXcr is AXhb by its code: AXhb's Data fields with its own numbers, two levels. */
    T_EQ(TA_Rows(axcr), 26u);
    T_ASSERT(TA_Row(axcr, TA_XHB1, 2, "Rang 2-# - Daten-# - Geheilte Trefferpunkte-#", "50"));
    T_ASSERT(TA_Row(axcr, TA_XHB2, 1, "Rang 1-# - Daten-# - Heilanteil-#", "0.10"));
    T_STREQ(TA_Obj(axcr) ? TA_Obj(axcr)->name : "", TA_T("Kriechen-# (Kriecher-#)"));
    /* AXit: an item's ability has no tooltips; Xhb2 names it beside AXhb, Xit1 is its Data A. */
    T_EQ(TA_Rows(axit), 16u);
    T_ASSERT(!TA_Has(axit, TA_ID('a', 't', 'p', '1')) && !TA_Has(axit, TA_XHB1));
    T_ASSERT(TA_Row(axit, TA_ID('X', 'i', 't', '1'), 1, "Rang 1-# - Daten-# - Ladungen-#", ta_ed ? "4" : "3"));
    T_ASSERT(TA_Row(axit, TA_XHB2, 1, "Rang 1-# - Daten-# - Heilanteil-#", "0.40"));
    T_ASSERT(TA_Row(axit, TA_ID('a', 'i', 't', 'e'), 0, "Werte-# - Gegenstands-Fähigkeit-#", "Wahr-#"));
    /* The tree: race, then Units, Heroes or Items; an ability World Editor hides is not in it. */
    T_STREQ(TA_Path(TA_AXHB), TA_T("Menschen-#/Einheiten-#"));
    T_STREQ(TA_Path(TA_AXHH), TA_T("Menschen-#/Helden-#"));
    T_STREQ(TA_Path(axor), TA_T("Orcs-#/Einheiten-#"));
    T_STREQ(TA_Path(axit), TA_T("Andere-#/Gegenstände (Fähigkeit)-#"));
    T_ASSERT(!TA_Obj(TA_ID('A', 'X', 'h', 'x')) && TA_Obj(TA_ID('A', 'H', 'h', 'b')));
    T_ASSERT((bool)TA_Obj(TA_ID('A', 'X', 't', 'f')) == (bool)ta_ed); /* version 1: The Frozen Throne's alone */
    /* The map's custom A000: AXhh with five levels; a level past the table's four columns shows the fourth. */
    uint32_t const a000 = TA_ID('A', '0', '0', '0');
    T_ASSERT(TA_Obj(a000) && TA_Obj(a000)->custom && TA_Obj(a000)->base == TA_AXHH);
    T_EQ(TA_Obj(a000) ? Ed_ObjLevels(TA_Obj(a000)) : 0, 5u);
    T_EQ(TA_Rows(a000), 52u); /* 12 with one value, a hero's two among them, and 8 for each of 5 levels */
    T_ASSERT(TA_Row(a000, TA_XHH1, 5, "Rang 5-# - Daten-# - Lichtfaktor-#", "2.50"));
    T_ASSERT(TA_Row(a000, TA_XHH1, 4, "Rang 4-# - Daten-# - Lichtfaktor-#", "1.50"));
    uint32_t customs = 0;
    FOR_EACH_ARRAY(edObj_t, o, edoe.objs) customs += o->custom;
    T_EQ(customs, 2u);
}

static void TA_StepFields(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TA_Walk(ta_heal)) ta_click = 0, te.stage++; break;
    case 1:
        if (!TA_Sel() || TA_Sel()->id != TA_AXHB || !TE_Find(TA_T("Feld (Fähigkeit)-#"))) break;
        T_ASSERT(edoe.tab == W3O_ABILITIES && TE_Find(TA_T("Wert (Fähigkeit)-#")));
        T_ASSERT(TE_Find(TA_T("Eigene Fähigkeiten-#")));
        TA_CheckHeal();
        TA_CheckOthers();
        te.stage++;
        break;
    case 2: if (TA_Walk(ta_light)) te.stage++; break;
    case 3:
        if (!TA_Sel() || TA_Sel()->id != TA_AXHH) break;
        T_EQ(TA_Rows(TA_AXHH), 36u); /* 12 with one value and 8 for each of 3 levels */
        T_ASSERT(TA_Row(TA_AXHH, TA_ID('a', 'r', 'e', 't'), 0, "Text-# - Tooltip Erlernen-#", "Heiliges Licht erlernen-#"));
        T_ASSERT(TA_Row(TA_AXHH, TA_ID('a', 'r', 'l', 'v'), 0, "Werte-# - Benötigte Heldenstufe-#",
                        ta_editions[ta_ed].hero));
        T_ASSERT(TA_Row(TA_AXHH, TA_XHH1, 2, "Rang 2-# - Daten-# - Lichtfaktor-#", "1.00"));
        T_ASSERT(TA_Row(TA_AXHH, TA_ID('X', 'h', 'h', 'u'), 3, "Rang 3-# - Daten-# - Beschworene Einheit-#", "hkni"));
        T_ASSERT(TA_Row(TA_AXHH, TA_ID('a', 't', 'p', '1'), 3, "Rang 3-# - Text-# - Tooltip-#", "Licht 3-#"));
        T_ASSERT(TA_Row(TA_AXHH, TA_ID('a', 'b', 'p', 'x'), 0, "Grafik-# - Knopfposition X-#", ta_ed ? "2" : "1"));
        T_ASSERT(!TA_Has(TA_AXHH, TA_XHB1) && !TA_Has(TA_AXHH, TA_XHB2));
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty()); /* looking is no edit */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, abilities_tab_shows_each_abilitys_own_fields_a_leveled_one_per_level) {
    FOR_LOOP(e, 2) {
        TE_Begin(TA_StepFields);
        Cvar_Set("fs_expansion", ta_editions[e].expansion);
        ta_ed = e, ta_click = 0;
        TE_Run(ta_editions[e].map);
        T_EQ(te.stage, 4u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A saved map's object file: the new object's record holds exactly the wanted modifications in the order of the
 * edits, each with its level and its data pointer, beside the records the map had. */
typedef struct {
    uint32_t id, type, level, pointer;
    int32_t i;
    float f;
    cstring_t s;
} taWant_t;

static void TA_CheckSaved(cstring_t path, cstring_t file, uint32_t id, uint32_t base, taWant_t const *want, uint32_t n) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(path, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *f = W3Map_Find(&doc, file), *t = W3Map_Find(&doc, "war3map.wts");
    objFile_t const *a = f ? f->data : NULL;
    objRecord_t const *r = a ? W3_ObjRecord(a, id) : NULL;
    T_ASSERT(a && r && t && t->data && r->base == base && ARRAY_COUNT(r->sets) == 1);
    T_EQ(r ? ARRAY_COUNT(r->sets[0].mods) : 0, n);
    FOR_LOOP(i, r && ARRAY_COUNT(r->sets[0].mods) == n ? n : 0) {
        objMod_t const *m = &r->sets[0].mods[i];
        T_ASSERT(m->id == want[i].id && m->type == want[i].type);
        T_ASSERT(m->level == want[i].level && m->pointer == want[i].pointer);
        if (m->type == OBJ_INT) T_EQ(m->value.i, want[i].i);
        else if (m->type == OBJ_UNREAL) T_ASSERT(m->value.f == want[i].f);
        else T_STREQ(W3_TextOf(t->data, m->value.s), want[i].s);
    }
    /* The records the map had are there still: the abilities' file had one changed and two custom, the buffs' in
     * The Frozen Throne one of each. */
    bool const abil = !strcmp(file, "war3map.w3a");
    T_EQ(a ? ARRAY_COUNT(a->original) : 99, abil || ta_ed ? 1u : 0u);
    T_EQ(a ? ARRAY_COUNT(a->custom) : 99, abil ? 3u : ta_ed ? 2u : 1u);
    W3Map_Free(&doc);
    free(saved);
}

/* By mouse and keyboard in each edition: the window's Edit menu makes a custom ability of AXhb named in the dialog
 * (A002, after the map's own). Down walks the list to Levels, Enter and typing make it six, and the list has a row
 * for each new level; then the fifth level's Data A, a row the list scrolls to. Each is one edit Undo takes back and
 * Redo brings again. A save holds exactly these modifications with their levels and data pointers; every edit undone,
 * a save is the map as read. */
static cstring_t const ta_heal5 = "Rang 5-# - Daten-# - Geheilte Trefferpunkte-#";

static void TA_StepMake(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TA_Walk(ta_heal)) te.stage++; break;
    case 1: if (TA_Sel() && TA_Sel()->id == TA_AXHB && TE_Click(TA_T("Bearbeiten-#"))) te.stage++; break;
    case 2: if (TE_Click(TA_T("Neues Objekt (Fähigkeit) ...-#"))) te.stage++; break;
    case 3:
        if (!TE_Find(TA_T("Eigenes Objekt (Fähigkeit)-#")) || !TE_Find(TA_T("Basis-Fähigkeit:-#"))) break;
        T_ASSERT(edoe.choice >= 0 && edoe.objs[edoe.choice].id == TA_AXHB);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 4: if (TA_Type(TA_NAME)) te.stage++; break;
    case 5: if (!strcmp(edoe.value, TA_NAME) && TE_Click(TA_T("OK-#"))) te.stage++; break;
    case 6: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 1) break;
        edObj_t const *o = TA_Sel();
        objMod_t const *m = TA_Mod(TA_ANAM, 0);
        T_ASSERT(o && o->custom && o->id == TA_NEW && o->base == TA_AXHB);
        T_STREQ(o ? o->name : "", TA_NAME);
        T_ASSERT(m && m->type == OBJ_STRING && !m->pointer);
        T_EQ(TA_Rows(TA_NEW), 34u);
        /* A custom ability shows what the map made of its base (docs/editor/object-editor.md, Values). */
        T_ASSERT(TA_Row(TA_NEW, TA_AMCS, 2, "Rang 2-# - Werte-# - Manakosten-#", "33"));
        T_ASSERT(TA_Row(TA_NEW, TA_AMCS, 1, "Rang 1-# - Werte-# - Manakosten-#", ta_editions[ta_ed].mana));
        T_ASSERT(TA_Row(TA_NEW, TA_XHB1, 3, "Rang 3-# - Daten-# - Geheilte Trefferpunkte-#", ta_editions[ta_ed].heal3));
        ta_way = SDLK_DOWN, ta_was[0] = -2, te.stage++;
        break;
    }
    case 7: if (TA_Seek(TA_ALEV, 0)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 8:
        if (ed.dialog != DLG_OBJECT || !TE_Find(TA_T("Fähigkeit-Wert - Werte-# - Ränge-#-#"))) break;
        T_ASSERT(TE_Find(TA_T("Zahl eingeben:-#")) && !strcmp(edoe.value, "3"));
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 9: TE_Type("6"), te.stage++; break;
    case 10: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 11: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 2) break;
        objMod_t const *m = TA_Mod(TA_ALEV, 0);
        T_ASSERT(m && m->type == OBJ_INT && m->value.i == 6 && !m->pointer);
        T_EQ(Ed_ObjLevels(TA_Sel()), 6u);
        T_EQ(TA_Rows(TA_NEW), 58u); /* 10 and 8 for each of 6 levels */
        T_ASSERT(TA_Row(TA_NEW, TA_XHB1, 5, ta_heal5, ta_editions[ta_ed].heal3)); /* past the table's: its last */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 12:
        if (ed.doc.done != 1) break;
        T_ASSERT(!TA_Mod(TA_ALEV, 0) && Ed_ObjLevels(TA_Sel()) == 3 && TA_Rows(TA_NEW) == 34);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 13:
        if (ed.doc.done != 2) break;
        T_EQ(Ed_ObjLevels(TA_Sel()), 6u);
        ta_way = SDLK_DOWN, ta_was[0] = -2, te.stage++;
        break;
    }
}

/* The second half: the fifth level's Data A by keyboard, the second level's Data B, and the saves. */
static void TA_StepEdit(void) {
    static taWant_t const want[] = {
        { TA_ANAM, OBJ_STRING, 0, 0, 0, 0, TA_NAME },
        { TA_ALEV, OBJ_INT, 0, 0, 6, 0, NULL },
        { TA_XHB1, OBJ_INT, 5, 1, 777, 0, NULL },
        { TA_XHB2, OBJ_UNREAL, 2, 2, 0, 0.5f, NULL },
    };
    if (te.stage < 14) {
        TA_StepMake();
        return;
    }
    switch (te.stage) {
    case 14: if (TA_Seek(TA_XHB1, 5)) te.stage++; break;
    case 15:
        if (!TE_Find(TA_T(ta_heal5))) break; /* scrolled to */
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 16:
        if (ed.dialog != DLG_OBJECT || strcmp(edoe.value, ta_editions[ta_ed].heal3)) break;
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 17: TE_Type("777"), te.stage++; break;
    case 18: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 19: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 3) break;
        objMod_t const *m = TA_Mod(TA_XHB1, 5);
        T_ASSERT(m && m->type == OBJ_INT && m->value.i == 777 && m->level == 5 && m->pointer == 1);
        T_ASSERT(!TA_Mod(TA_XHB1, 4) && !TA_Mod(TA_XHB1, 6) && !TA_Mod(TA_XHB1, 0));
        T_ASSERT(TA_Row(TA_NEW, TA_XHB1, 5, ta_heal5, "777"));
        T_ASSERT(TA_Row(TA_NEW, TA_XHB1, 6, "Rang 6-# - Daten-# - Geheilte Trefferpunkte-#", ta_editions[ta_ed].heal3));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 20:
        if (ed.doc.done != 2) break;
        T_ASSERT(!TA_Mod(TA_XHB1, 5) && TA_Row(TA_NEW, TA_XHB1, 5, ta_heal5, ta_editions[ta_ed].heal3));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 21: {
        if (ed.doc.done != 3) break;
        w3ObjField_t const *part = W3_ObjField(&edoe.data[W3O_ABILITIES], TA_XHB2);
        T_ASSERT(TA_Mod(TA_XHB1, 5) && part && Ed_ObjSetField(TA_Sel(), part, 2, "0.5"));
        objMod_t const *m = TA_Mod(TA_XHB2, 2);
        T_ASSERT(m && m->type == OBJ_UNREAL && m->level == 2 && m->pointer == 2); /* Data B */
        T_ASSERT(TA_Row(TA_NEW, TA_XHB2, 2, "Rang 2-# - Daten-# - Heilanteil-#", "0.50"));
        T_EQ(ed.doc.done, 4u);
        te.stage++;
        break;
    }
    case 22:
        if (ed.doc.done) {
            TE_Key(SDLK_z, KMOD_LCTRL);
            break;
        }
        T_ASSERT(!W3_ObjRecord(TA_File("war3map.w3a"), TA_NEW));
        TE_RemoveSaved(ta_editions[ta_ed].saved);
        T_ASSERT(Ed_SaveAs(ta_editions[ta_ed].saved));
        T_ASSERT(TE_SameAs(ta_editions[ta_ed].saved, ta_editions[ta_ed].map));
        te.stage++;
        break;
    case 23:
        if (ed.doc.done < 4) {
            TE_Key(SDLK_y, KMOD_LCTRL);
            break;
        }
        TE_RemoveSaved(ta_editions[ta_ed].edited);
        T_ASSERT(Ed_SaveAs(ta_editions[ta_ed].edited));
        TA_CheckSaved(ta_editions[ta_ed].edited, "war3map.w3a", TA_NEW, TA_AXHB, want, sizeof(want) / sizeof(*want));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, abilities_tab_makes_a_leveled_custom_ability_and_saves_it_as_world_editor_does) {
    FOR_LOOP(e, 2) {
        TE_Begin(TA_StepEdit);
        Cvar_Set("fs_expansion", ta_editions[e].expansion);
        ta_ed = e, ta_click = 0;
        TE_Run(ta_editions[e].map);
        T_EQ(te.stage, 24u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The Buffs/Effects tab in each edition: its tree as the abilities', a buff named by its EditorName or else its
 * Bufftip (The Frozen Throne's map gives BXhb another), eight fields and none per level. The Edit menu makes a custom
 * buff of the effect XXhb (B000, after the map's own in The Frozen Throne); the saved war3map.w3h, a file Reign of
 * Chaos's map did not have, holds its name and nothing else. */
static cstring_t const ta_effect[] = { "Modul-#", "Objekt-Editor-#", "Zauber-Typ-#", "Standard-Zauber-#",
                                       "Menschen-#", "Einheiten-#", "Heilen (Effekt)-#", NULL };

static void TA_CheckBuffs(void) {
    uint32_t const bxhb = TA_ID('B', 'X', 'h', 'b'), bxhh = TA_ID('B', 'X', 'h', 'h'), bxit = TA_ID('B', 'X', 'i', 't');
    T_ASSERT(edoe.tab == W3O_BUFFS && TE_Find(TA_T("Feld (Zauber)-#")) && TE_Find(TA_T("Wert (Zauber)-#")));
    T_EQ(TA_Rows(TA_XXHB), 8u);
    T_EQ(Ed_ObjLevels(TA_Sel()), 1u);
    T_ASSERT(TA_Row(TA_XXHB, TA_FNAM, 0, "Text-# - Name (nur Editor)-#", "Heilen (Effekt)-#"));
    T_ASSERT(TA_Row(TA_XXHB, TA_ID('f', 'e', 'f', 'f'), 0, "Werte-# - Ist ein Effekt-#", "Wahr-#"));
    T_ASSERT(TA_Row(TA_XXHB, TA_ID('f', 'm', 's', 'p'), 0, "Grafik-# - Geschoss-Tempo-#", "900"));
    T_ASSERT(TA_Row(bxhb, TA_ID('f', 'm', 's', 'p'), 0, "Grafik-# - Geschoss-Tempo-#", ta_ed ? "1100" : "1000"));
    T_ASSERT(TA_Row(bxhb, TA_ID('f', 't', 'i', 'p'), 0, "Text-# - Tooltip-#", ta_ed ? "Karte geheilt-#" : "Geheilt-#"));
    T_ASSERT(TA_Row(bxhb, TA_ID('f', 'u', 'b', 'e'), 0, "Text-# - Tooltip erweitert-#",
                    "Diese Einheit wird geheilt, langsam-#"));
    T_ASSERT(TA_Row(bxhb, TA_ID('f', 'r', 'a', 'c'), 0, "Werte-# - Volk-#", "Menschen-#"));
    T_STREQ(TA_Obj(bxhb) ? TA_Obj(bxhb)->name : "", TA_T(ta_ed ? "Karte geheilt-#" : "Geheilt-#"));
    T_STREQ(TA_Obj(bxhh) ? TA_Obj(bxhh)->name : "", TA_T("Licht (Zaubernder)-#"));
    T_STREQ(TA_Path(bxhh), TA_T("Menschen-#/Helden-#"));
    T_STREQ(TA_Path(bxit), TA_T("Andere-#/Gegenstände (Zauber)-#"));
    T_ASSERT(!TA_Obj(TA_ID('B', 'X', 'h', 'x')) && (bool)TA_Obj(TA_ID('B', 'X', 't', 'f')) == (bool)ta_ed);
    edObj_t const *b000 = TA_Obj(TA_ID('B', '0', '0', '0'));
    T_ASSERT((bool)b000 == (bool)ta_ed && (!b000 || (b000->custom && !strcmp(b000->name, "Karten-Zauber-X"))));
    T_ASSERT(TE_Find(TA_T("Eigene Zauber-#")) && ed.doc.count == 0);
}

static void TA_StepBuff(void) {
    static taWant_t const want[] = { { TA_FNAM, OBJ_STRING, 0, 0, 0, 0, TA_BUFF } };
    uint32_t const id = ta_editions[ta_ed].buff;
    switch (te.stage) {
    case 0: if (ed.doc.open && TA_Walk(ta_effect)) te.stage++; break;
    case 1:
        if (!TA_Sel() || TA_Sel()->id != TA_XXHB || !TE_Find(TA_T("Feld (Zauber)-#"))) break;
        TA_CheckBuffs();
        te.stage++;
        break;
    case 2: if (TE_Click(TA_T("Bearbeiten-#"))) te.stage++; break;
    case 3: if (TE_Click(TA_T("Neues Objekt (Zauber) ...-#"))) te.stage++; break;
    case 4:
        if (!TE_Find(TA_T("Eigenes Objekt (Zauber)-#")) || !TE_Find(TA_T("Basis-Zauber:-#"))) break;
        T_ASSERT(edoe.choice >= 0 && edoe.objs[edoe.choice].id == TA_XXHB);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 5: if (TA_Type(TA_BUFF)) te.stage++; break;
    case 6: if (!strcmp(edoe.value, TA_BUFF) && TE_Click(TA_T("OK-#"))) te.stage++; break;
    case 7: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 1) break;
        edObj_t const *o = TA_Sel();
        T_ASSERT(o && o->custom && o->id == id && o->base == TA_XXHB);
        T_STREQ(o ? o->name : "", TA_BUFF);
        T_ASSERT(TA_Row(id, TA_ID('f', 'e', 'f', 'f'), 0, "Werte-# - Ist ein Effekt-#", "Wahr-#"));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 8:
        if (ed.doc.done) break;
        T_ASSERT(!TA_Obj(id) && (!TA_File("war3map.w3h") || !W3_ObjRecord(TA_File("war3map.w3h"), id)));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 9:
        if (ed.doc.done != 1) break;
        TE_RemoveSaved(ta_editions[ta_ed].buffed);
        T_ASSERT(Ed_SaveAs(ta_editions[ta_ed].buffed));
        TA_CheckSaved(ta_editions[ta_ed].buffed, "war3map.w3h", id, TA_XXHB, want, 1);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, buffs_tab_lists_buffs_and_effects_and_saves_a_custom_one) {
    FOR_LOOP(e, 2) {
        TE_Begin(TA_StepBuff);
        Cvar_Set("fs_expansion", ta_editions[e].expansion);
        ta_ed = e, ta_click = 0;
        TE_Run(ta_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}
