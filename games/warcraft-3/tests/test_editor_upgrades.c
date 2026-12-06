/*
 * test_editor_upgrades.c - the Object Editor's Upgrades tab (games/warcraft-3/editor/ed_object.c, ed_object_ui.c,
 * games/warcraft-3/common/w3_objects.c, docs/editor/upgrades.md) with test_editor.h's hand, on the pathing maps
 * Maps\Editor\Pathing.w3m (no war3map.w3q) and .w3x (tools/wc3fixturegen.py codec_object: Rhme changed to four
 * levels and named Red by war3map.wts, the custom R000 and R001 of it). The fixture data (resources-src/EditorData)
 * differs per edition and from retail:
 *   - Units\UpgradeMetaData.slk: gnam, gnsf, gtp1, gub1, ghk1, gar1 a value per level (repeat), greq and grqc a key
 *     per level (appendIndex), gbpx and gbpy Buttonpos's two elements, glvl 1 to 12 (TFT 14), the costs, two effects
 *     with their base, mod and code (effectType, effectIndex), grac, gcls, ginh;
 *   - Units\UpgradeEffectMetaData.slk: rhpx with a base and a mod, rlev with a code as well, limits of their own;
 *   - Units\UpgradeData.slk: RXhw (human, 3 levels, gold 130 and 45 a level, TFT 137 and 52, effect rhpx), RXoa (orc,
 *     1 level, effect rlev), Rhme (the game fixtures' upgrade), and RXtf marked version 1 in The Frozen Throne's;
 *   - the races' UpgradeFunc.txt and UpgradeStrings.txt: RXhw's Ubertip quoted with a comma of its own, its Tip one
 *     value short of its levels, Requires1 and Requires2;
 *   - UI\UnitEditorData.txt's unitRace (TFT's in another order), upgradeClass and upgradeEffect, the categories data
 *     and tech, and every string tagged with its edition.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TU_TEXTS 8 // edition texts TU_T keeps at once: a step names at most this many
#define TU_ID(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TU_RXHW TU_ID('R', 'X', 'h', 'w') /* the fixture's upgrade of three levels, the base of the edits */
#define TU_RHME TU_ID('R', 'h', 'm', 'e') /* the upgrade The Frozen Throne's map changes */
#define TU_GNAM TU_ID('g', 'n', 'a', 'm') /* Name, a value per level */
#define TU_GLVL TU_ID('g', 'l', 'v', 'l') /* Levels */
#define TU_GGLM TU_ID('g', 'g', 'l', 'm') /* Gold Increment */
#define TU_GEF1 TU_ID('g', 'e', 'f', '1') /* Effect 1 */
#define TU_NAME "Wellen-Einkommen"        /* the custom upgrade's name */
#define TU_NAME7 "Wellen-Einkommen VII"   /* and its seventh level's */
#define TU_TYPED 12 // bytes typed a step: Nuklear takes at most NK_INPUT_MAX - 1 (15) a frame

/* The edition a test runs in: its fs_expansion, the letter its strings end in, the pathing map and where the test
 * saves, the new custom upgrade's id (the map's own R000 and R001 come first), the custom upgrades the map has, and
 * RXhw's gold, its increment and its effect's base as the list shows them. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved, edited;
    uint32_t id, customs;
    cstring_t gold, more, base, posx;
} const tu_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Upgrades.w3m", "Maps\\Doc\\Upgraded.w3m", TU_ID('R', '0', '0', '0'), 0, "130",
      "45", "12.00", "1" },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Upgrades.w3x", "Maps\\Doc\\Upgraded.w3x", TU_ID('R', '0', '0', '2'), 2,
      "137", "52", "19.00", "2" },
};

static uint32_t tu_ed;     /* the edition of the running test */
static uint32_t tu_click;  /* the next click of the running walk */
static SDL_Keycode tu_way; /* TU_Seek's key: Up or Down, the other one once the list ends */
static int32_t tu_was[2];  /* TU_Seek: the row before its last key */
static uint32_t tu_typed;  /* TU_Type: the bytes typed so far */

static cstring_t TU_T(cstring_t text) {
    static char out[TU_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tu_editions[tu_ed].tag, out[next++ % TU_TEXTS], ED_MAX_STRING);
}

static bool TU_Walk(cstring_t const *walk) {
    if (!walk[tu_click]) return true;
    if (TE_Click(TU_T(walk[tu_click]))) tu_click++;
    return false;
}

/* A text longer than a frame takes, TU_TYPED bytes a step; true once it is all typed. */
static bool TU_Type(cstring_t text) {
    char part[TU_TYPED + 1];
    if (tu_typed >= strlen(text)) return tu_typed = 0, true;
    snprintf(part, sizeof(part), "%s", text + tu_typed);
    tu_typed += (uint32_t)strlen(part);
    TE_Type(part);
    return false;
}

static edObj_t const *TU_Sel(void) { return edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL; }

/* Whether the chosen upgrade's field at a level is named label in the list and shows value. */
static bool TU_Row(uint32_t id, uint32_t level, cstring_t label, cstring_t value) {
    w3ObjData_t const *d = &edoe.data[W3O_UPGRADES];
    w3ObjField_t const *f = W3_ObjField(d, id);
    char name[3 * ED_MAX_STRING], raw[W3O_MAX_VALUE] = "", shown[W3O_MAX_VALUE];
    if (!f || !TU_Sel() || !Ed_ObjFieldShown(TU_Sel(), f)) return false;
    Ed_ObjLabel((uint32_t)(f - d->fields), level, name, sizeof(name));
    Ed_ObjValue(TU_Sel(), f, level, raw, sizeof(raw));
    Ed_ObjShown(f, raw, shown, sizeof(shown));
    if (strcmp(name, TU_T(label)) || strcmp(shown, TU_T(value)))
        fprintf(stderr, "TU_Row %.4s:%u is \"%s\" = \"%s\"\n", (char const *)&id, (unsigned)level, name, shown);
    return !strcmp(name, TU_T(label)) && !strcmp(shown, TU_T(value));
}

/* The rows the chosen upgrade's list has: each field it shows once, a leveled one once per level; 0 when a label is
 * a key World Editor's strings lack. */
static uint32_t TU_Rows(void) {
    w3ObjData_t const *d = &edoe.data[W3O_UPGRADES];
    uint32_t n = 0;
    FOR_LOOP(f, TU_Sel() ? ARRAY_COUNT(d->fields) : 0) {
        bool const leveled = W3_ObjLeveled(d, &d->fields[f]);
        char label[3 * ED_MAX_STRING];
        if (!Ed_ObjFieldShown(TU_Sel(), &d->fields[f])) continue;
        Ed_ObjLabel(f, leveled ? 1 : 0, label, sizeof(label));
        if (strstr(label, "WESTRING_") || strstr(label, "%s")) return 0;
        n += leveled ? Ed_ObjLevels(TU_Sel()) : 1;
    }
    return n;
}

/* The value drawn after a label, as the list draws the pair; NULL when the row is outside the pane. */
static cstring_t TU_Drawn(cstring_t label) {
    teText_t const *t = TE_Find(TU_T(label));
    return t && t + 1 < te.texts + te.num_texts ? t[1].text : NULL;
}

static bool TU_Shows(cstring_t label, cstring_t value) {
    cstring_t const drawn = TU_Drawn(label);
    return drawn && !strcmp(drawn, TU_T(value));
}

/* Up and Down along the field list until a field's row at a level is the chosen one: one key a step. */
static bool TU_Seek(uint32_t id, uint32_t level) {
    w3ObjData_t const *d = &edoe.data[W3O_UPGRADES];
    if (edoe.field >= 0 && d->fields[edoe.field].id == id && edoe.level == level) return true;
    if (edoe.field == tu_was[0] && (int32_t)edoe.level == tu_was[1] && edoe.field >= 0)
        tu_way = tu_way == SDLK_UP ? SDLK_DOWN : SDLK_UP;
    tu_was[0] = edoe.field, tu_was[1] = (int32_t)edoe.level;
    TE_Key(tu_way, 0);
    return false;
}

static objFile_t const *TU_File(void) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.w3q");
    return f ? f->data : NULL;
}

static objMod_t const *TU_Mod(uint32_t field, uint32_t level) {
    objFile_t const *q = TU_File();
    return q ? W3_ObjMod(W3_ObjRecord(q, tu_editions[tu_ed].id), field, level) : NULL;
}

/* The tab in each edition by mouse: its tree lists the standard upgrades under their race and shows each field the
 * metadata gives by its World Editor name, a field with a value per level once for each of the upgrade's levels with
 * the level before it, an effect's values named after the effect and left out when the effect has none. The values are
 * the tables' and the profile files': a level's element of a list, the last when the list is short, a quoted one with
 * its comma, a key per level for the requirements. The Frozen Throne lists its own upgrade and the map's. */
static cstring_t const tu_orc[] = { "Modul-#", "Objekt-Editor-#", "Ausbaustufen-Typ-#", "Standard-Ausbaustufen-#",
                                    "Orcs-#", "Orc-Rüstung-#", NULL };
static cstring_t const tu_human[] = { "Menschen-#", "Eisenschwerter-# (Ost-#)", NULL };
static cstring_t const tu_map[] = { "Red", NULL }; /* Rhme by the name the map gives its first level */

static void TU_StepFields(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TU_Walk(tu_orc)) tu_click = 0, te.stage++; break;
    case 1:
        if (!TU_Sel() || !TE_Find(TU_T("Feld (Ausbaustufe)-#"))) break;
        T_ASSERT(edoe.tab == W3O_UPGRADES && TE_Find(TU_T("Wert (Ausbaustufe)-#")));
        T_EQ(TU_Rows(), 25u); /* 17 with one value, rlev's three among them, and 8 for the one level */
        T_ASSERT(TU_Shows("Daten-# - Effekt 1-#", "Zauberstufen-Bonus-#"));
        T_ASSERT(TU_Shows("Daten-# - Effekt 2-#", "Nichts-#") && !TE_Drawn(TU_T("Effekt 2 - ")));
        T_ASSERT(TU_Row(TU_ID('g', 'c', 'o', '1'), 0, "Daten-# - Effekt 1 - Zauberstufe - Fähigkeit-#-#", "AXsl"));
        T_ASSERT(TU_Row(TU_ID('g', 'b', 'a', '1'), 0, "Daten-# - Effekt 1 - Zauberstufe - Basis-#-#", "1.00"));
        T_ASSERT(TU_Row(TU_ID('g', 'r', 'a', 'c'), 0, "Werte-# - Volk-#", "Orcs-#"));
        T_ASSERT(TU_Row(TU_ID('g', 'c', 'l', 's'), 0, "Werte-# - Klasse-#", "Rüstung-#"));
        T_ASSERT(TU_Row(TU_GLVL, 0, "Werte-# - Stufen-#", "1"));
        T_ASSERT(TU_Row(TU_ID('g', 'g', 'l', 'b'), 0, "Werte-# - Goldkosten Basis-#", tu_ed ? "77" : "70"));
        T_ASSERT(TU_Row(TU_GNAM, 1, "Stufe 1-# - Text-# - Name-#", "Orc-Rüstung-#"));
        T_ASSERT(TU_Row(TU_ID('g', 'b', 'p', 'y'), 0, "Grafik-# - Knopfposition Y-#", tu_ed ? "1" : "2"));
        te.stage++;
        break;
    case 2: if (TU_Walk(tu_human)) tu_click = 0, te.stage++; break;
    case 3: {
        if (!TU_Sel() || TU_Sel()->id != TU_RXHW) break;
        T_EQ(TU_Rows(), 40u); /* 16 with one value (rhpx has no code) and 8 for each of 3 levels */
        T_EQ(Ed_ObjLevels(TU_Sel()), 3u);
        T_ASSERT(TU_Row(TU_GNAM, 2, "Stufe 2-# - Text-# - Name-#", "Stahlschwerter-#"));
        T_ASSERT(TU_Row(TU_ID('g', 't', 'p', '1'), 3, "Stufe 3-# - Text-# - Tooltip-#", "Zu Stahl-#"));
        T_ASSERT(TU_Row(TU_ID('g', 'u', 'b', '1'), 1, "Stufe 1-# - Text-# - Tooltip erweitert-#",
                        "Mehr Schaden, ein wenig-#"));
        T_ASSERT(TU_Row(TU_ID('g', 'u', 'b', '1'), 2, "Stufe 2-# - Text-# - Tooltip erweitert-#",
                        "Noch mehr Schaden-#"));
        T_ASSERT(TU_Row(TU_ID('g', 'h', 'k', '1'), 3, "Stufe 3-# - Text-# - Hotkey-#", "M"));
        T_ASSERT(TU_Row(TU_ID('g', 'a', 'r', '1'), 2, "Stufe 2-# - Grafik-# - Symbol-#",
                        "ReplaceableTextures\\CommandButtons\\BTNTestRXhw2-#.blp"));
        T_ASSERT(TU_Row(TU_ID('g', 'r', 'e', 'q'), 1, "Stufe 1-# - Technik-# - Voraussetzungen-#", ""));
        T_ASSERT(TU_Row(TU_ID('g', 'r', 'e', 'q'), 2, "Stufe 2-# - Technik-# - Voraussetzungen-#", "hXbl"));
        T_ASSERT(TU_Row(TU_ID('g', 'r', 'e', 'q'), 3, "Stufe 3-# - Technik-# - Voraussetzungen-#", "hXbl,hXca"));
        T_ASSERT(TU_Row(TU_ID('g', 'b', 'p', 'x'), 0, "Grafik-# - Knopfposition X-#", tu_editions[tu_ed].posx));
        T_ASSERT(TU_Row(TU_ID('g', 'g', 'l', 'b'), 0, "Werte-# - Goldkosten Basis-#", tu_editions[tu_ed].gold));
        T_ASSERT(TU_Row(TU_GGLM, 0, "Werte-# - Goldkosten Zuwachs-#", tu_editions[tu_ed].more));
        T_ASSERT(TU_Row(TU_ID('g', 'b', 'a', '1'), 0, "Daten-# - Effekt 1 - Trefferpunkte - Basis-#-#",
                        tu_editions[tu_ed].base));
        T_ASSERT(TU_Row(TU_ID('g', 'i', 'n', 'h'), 0, "Werte-# - Stufen übertragen-#", "Falsch-#"));
        T_ASSERT(!Ed_ObjFieldShown(TU_Sel(), W3_ObjField(&edoe.data[W3O_UPGRADES], TU_ID('g', 'c', 'o', '1'))));
        T_ASSERT(TU_Shows("Daten-# - Effekt 1-#", "Trefferpunkt-Bonus-#"));
        bool torches = false; /* RXtf is version 1: The Frozen Throne's alone */
        FOR_EACH_ARRAY(edObj_t, o, edoe.objs) torches |= o->id == TU_ID('R', 'X', 't', 'f');
        T_ASSERT(torches == (bool)tu_ed && !TE_Find("Fackeln-R") && (bool)TE_Find("Fackeln-X") == (bool)tu_ed);
        uint32_t customs = 0;
        FOR_EACH_ARRAY(edObj_t, o, edoe.objs) customs += o->custom;
        T_EQ(customs, tu_editions[tu_ed].customs);
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty()); /* looking is no edit */
        if (!tu_ed) TE_Key(SDLK_q, KMOD_LCTRL), te.stage = 6;
        else te.stage++;
        break;
    }
    case 4: if (TU_Walk(tu_map)) te.stage++; break;
    case 5:
        /* The map's war3map.w3q: Rhme has four levels now, the first's name war3map.wts's, the fourth's its own. */
        if (!TU_Sel() || TU_Sel()->id != TU_RHME) break;
        T_EQ(Ed_ObjLevels(TU_Sel()), 4u);
        T_ASSERT(TU_Row(TU_GNAM, 4, "Stufe 4-# - Text-# - Name-#", "Stufe vier"));
        T_ASSERT(TU_Row(TU_GNAM, 2, "Stufe 2-# - Text-# - Name-#", "Schmiedekunst-#"));
        T_ASSERT(Ed_ObjModified(TU_Sel(), W3_ObjField(&edoe.data[W3O_UPGRADES], TU_GNAM), 4));
        T_ASSERT(!Ed_ObjModified(TU_Sel(), W3_ObjField(&edoe.data[W3O_UPGRADES], TU_GNAM), 2));
        T_ASSERT(TU_Row(TU_ID('g', 'g', 'l', 'b'), 0, "Werte-# - Goldkosten Basis-#", "110"));
        T_ASSERT(TE_Find(TU_T("Eigene Ausbaustufen-#")) && ed.doc.count == 0);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, upgrades_tab_shows_every_field_and_a_leveled_one_per_level) {
    FOR_LOOP(e, 2) {
        TE_Begin(TU_StepFields);
        Cvar_Set("fs_expansion", tu_editions[e].expansion);
        tu_ed = e, tu_click = 0;
        TE_Run(tu_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The saved map's war3map.w3q: the new upgrade's record holds exactly the edits' modifications, a leveled field's
 * with its level and any other's with level 0, none with a data pointer, the texts in war3map.wts. */
static void TU_CheckSaved(cstring_t path) {
    static struct { uint32_t id, type, level; int32_t i; cstring_t s; } const want[] = {
        { TU_GNAM, OBJ_STRING, 1, 0, TU_NAME },
        { TU_GLVL, OBJ_INT, 0, 10, NULL },
        { TU_GGLM, OBJ_INT, 0, 50, NULL },
        { TU_GNAM, OBJ_STRING, 7, 0, TU_NAME7 },
        { TU_GEF1, OBJ_STRING, 0, 0, "" },
    };
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(path, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *f = W3Map_Find(&doc, "war3map.w3q"), *t = W3Map_Find(&doc, "war3map.wts");
    objFile_t const *q = f ? f->data : NULL;
    objRecord_t const *r = q ? W3_ObjRecord(q, tu_editions[tu_ed].id) : NULL;
    T_ASSERT(q && r && t && t->data && r->base == TU_RXHW && ARRAY_COUNT(r->sets) == 1);
    T_EQ(q ? ARRAY_COUNT(q->custom) : 0, tu_editions[tu_ed].customs + 1);
    T_EQ(q ? ARRAY_COUNT(q->original) : 99, tu_ed ? 1u : 0u);
    T_EQ(r ? ARRAY_COUNT(r->sets[0].mods) : 0, (uint32_t)(sizeof(want) / sizeof(*want)));
    FOR_LOOP(i, r && ARRAY_COUNT(r->sets[0].mods) == sizeof(want) / sizeof(*want) ? sizeof(want) / sizeof(*want) : 0) {
        objMod_t const *m = &r->sets[0].mods[i];
        T_ASSERT(m->id == want[i].id && m->type == want[i].type && m->level == want[i].level && !m->pointer);
        if (m->type == OBJ_INT) T_EQ(m->value.i, want[i].i);
        else T_STREQ(W3_TextOf(t->data, m->value.s), want[i].s);
    }
    W3Map_Free(&doc);
    free(saved);
}

/* By mouse and keyboard in each edition: the window's Edit menu makes a custom upgrade of RXhw named in the dialog
 * (R000, after the map's own in The Frozen Throne). Down walks the list to Levels, Enter and typing make it ten, and
 * the list has a row for each new level; then the gold increment, and the seventh level's name, a row the list scrolls
 * to. Each is one edit Undo takes back and Redo brings again. Effect 1 takes the choice of none. A save holds exactly
 * these modifications with their levels; every edit undone, a save is the map as read. */
static cstring_t const tu_rxhw[] = { "Modul-#", "Objekt-Editor-#", "Ausbaustufen-Typ-#", "Standard-Ausbaustufen-#",
                                     "Menschen-#", "Eisenschwerter-# (Ost-#)", NULL };

static cstring_t const tu_name7 = "Stufe 7-# - Text-# - Name-#";

/* The first half: the custom upgrade made, its levels set to ten, undone and redone. */
static void TU_StepMake(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TU_Walk(tu_rxhw)) te.stage++; break;
    case 1: if (TU_Sel() && TU_Sel()->id == TU_RXHW && TE_Click(TU_T("Bearbeiten-#"))) te.stage++; break;
    case 2: if (TE_Click(TU_T("Neues Objekt (Ausbaustufe) ...-#"))) te.stage++; break;
    case 3:
        if (!TE_Find(TU_T("Eigenes Objekt (Ausbaustufe)-#")) || !TE_Find(TU_T("Basis-Ausbaustufe:-#"))) break;
        T_ASSERT(edoe.choice >= 0 && edoe.objs[edoe.choice].id == TU_RXHW);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 4: if (TU_Type(TU_NAME)) te.stage++; break;
    case 5: if (!strcmp(edoe.value, TU_NAME) && TE_Click(TU_T("OK-#"))) te.stage++; break;
    case 6: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 1) break;
        edObj_t const *o = TU_Sel();
        objMod_t const *m = TU_Mod(TU_GNAM, 1);
        T_ASSERT(o && o->custom && o->id == tu_editions[tu_ed].id && o->base == TU_RXHW);
        T_STREQ(o ? o->name : "", TU_T(TU_NAME " (Ost-#)")); /* the base's suffix is its own until it is changed */
        T_ASSERT(m && m->type == OBJ_STRING && !TU_Mod(TU_GNAM, 0) && TE_Find(TU_T("Eigene Ausbaustufen-#")));
        T_EQ(TU_Rows(), 40u);
        T_ASSERT(TU_Row(TU_GNAM, 1, "Stufe 1-# - Text-# - Name-#", TU_NAME));
        T_ASSERT(TU_Row(TU_GNAM, 2, "Stufe 2-# - Text-# - Name-#", "Stahlschwerter-#")); /* the base's still */
        tu_way = SDLK_DOWN, tu_was[0] = -2, te.stage++;
        break;
    }
    case 7: if (TU_Seek(TU_GLVL, 0)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 8:
        if (ed.dialog != DLG_OBJECT || !TE_Find(TU_T("Ausbaustufe-Wert - Werte-# - Stufen-#-#"))) break;
        T_ASSERT(TE_Find(TU_T("Zahl eingeben:-#")) && !strcmp(edoe.value, "3"));
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 9: TE_Type("10"), te.stage++; break;
    case 10: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 11: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 2) break;
        objMod_t const *m = TU_Mod(TU_GLVL, 0);
        T_ASSERT(m && m->type == OBJ_INT && m->value.i == 10 && !m->pointer);
        T_EQ(Ed_ObjLevels(TU_Sel()), 10u);
        T_EQ(TU_Rows(), 96u); /* 16 and 8 for each of 10 levels */
        T_ASSERT(TU_Row(TU_GNAM, 7, tu_name7, "Mithrilschwerter-#")); /* past the base's levels: its last */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 12:
        if (ed.doc.done != 1) break;
        T_ASSERT(!TU_Mod(TU_GLVL, 0) && Ed_ObjLevels(TU_Sel()) == 3 && TU_Rows() == 40);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 13:
        if (ed.doc.done != 2) break;
        T_EQ(Ed_ObjLevels(TU_Sel()), 10u);
        tu_way = SDLK_UP, tu_was[0] = -2, te.stage++; /* the increment is a few rows above Levels */
        break;
    }
}

/* The second half: the gold increment, the seventh level's name, Effect 1, and the saves. */
static void TU_StepEdit(void) {
    w3ObjData_t const *d = &edoe.data[W3O_UPGRADES];
    cstring_t const name7 = tu_name7;
    if (te.stage < 14) {
        TU_StepMake();
        return;
    }
    switch (te.stage) {
    case 14: if (TU_Seek(TU_GGLM, 0)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 15:
        if (ed.dialog != DLG_OBJECT || strcmp(edoe.value, tu_editions[tu_ed].more)) break;
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 16: TE_Type("50"), te.stage++; break;
    case 17: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 18: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 3) break;
        objMod_t const *m = TU_Mod(TU_GGLM, 0);
        T_ASSERT(m && m->type == OBJ_INT && m->value.i == 50);
        T_ASSERT(TU_Row(TU_GGLM, 0, "Werte-# - Goldkosten Zuwachs-#", "50"));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 19:
        if (ed.doc.done != 2) break;
        T_ASSERT(!TU_Mod(TU_GGLM, 0));
        T_ASSERT(TU_Row(TU_GGLM, 0, "Werte-# - Goldkosten Zuwachs-#", tu_editions[tu_ed].more));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 20:
        if (ed.doc.done != 3) break;
        T_ASSERT(!TE_Find(TU_T(name7))); /* the seventh level's rows are past the pane's end */
        tu_way = SDLK_DOWN, tu_was[0] = -2, te.stage++;
        break;
    case 21: if (TU_Seek(TU_GNAM, 7)) te.stage++; break;
    case 22:
        if (!TU_Shows(name7, "Mithrilschwerter-#")) break; /* scrolled to */
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 23:
        if (ed.dialog != DLG_OBJECT || !TE_Find(TU_T("Text eingeben (Ausbaustufe):-#"))) break;
        T_STREQ(edoe.value, TU_T("Mithrilschwerter-#"));
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 24: if (TU_Type(TU_NAME7)) te.stage++; break;
    case 25: if (!strcmp(edoe.value, TU_NAME7)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 26: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 4) break;
        objMod_t const *m = TU_Mod(TU_GNAM, 7);
        T_ASSERT(m && m->type == OBJ_STRING && m->level == 7 && !m->pointer && TU_Shows(name7, TU_NAME7));
        T_ASSERT(!TU_Mod(TU_GNAM, 6) && !TU_Mod(TU_GNAM, 8) && TU_Mod(TU_GNAM, 1));
        T_ASSERT(TU_Row(TU_GNAM, 6, "Stufe 6-# - Text-# - Name-#", "Mithrilschwerter-#"));
        T_STREQ(TU_Sel()->name, TU_T(TU_NAME " (Ost-#)")); /* the tree names it by its first level */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 27:
        if (ed.doc.done != 3) break;
        T_ASSERT(!TU_Mod(TU_GNAM, 7) && TU_Row(TU_GNAM, 7, name7, "Mithrilschwerter-#"));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 28: {
        if (ed.doc.done != 4) break;
        w3ObjField_t const *effect = W3_ObjField(d, TU_GEF1);
        T_ASSERT(TU_Mod(TU_GNAM, 7) && effect && Ed_ObjSetField(TU_Sel(), effect, 0, ""));
        T_ASSERT(TU_Row(TU_GEF1, 0, "Daten-# - Effekt 1-#", "Nichts-#"));
        T_ASSERT(!Ed_ObjFieldShown(TU_Sel(), W3_ObjField(d, TU_ID('g', 'b', 'a', '1')))); /* no effect, no values */
        T_EQ(TU_Rows(), 94u);
        T_EQ(ed.doc.done, 5u);
        te.stage++;
        break;
    }
    case 29:
        if (ed.doc.done) {
            TE_Key(SDLK_z, KMOD_LCTRL);
            break;
        }
        T_ASSERT(!TU_File() || !W3_ObjRecord(TU_File(), tu_editions[tu_ed].id));
        TE_RemoveSaved(tu_editions[tu_ed].saved);
        T_ASSERT(Ed_SaveAs(tu_editions[tu_ed].saved));
        T_ASSERT(TE_SameAs(tu_editions[tu_ed].saved, tu_editions[tu_ed].map));
        te.stage++;
        break;
    case 30:
        if (ed.doc.done < 5) {
            TE_Key(SDLK_y, KMOD_LCTRL);
            break;
        }
        TE_RemoveSaved(tu_editions[tu_ed].edited);
        T_ASSERT(Ed_SaveAs(tu_editions[tu_ed].edited));
        TU_CheckSaved(tu_editions[tu_ed].edited);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, upgrades_tab_makes_a_leveled_custom_upgrade_and_saves_it_as_world_editor_does) {
    FOR_LOOP(e, 2) {
        TE_Begin(TU_StepEdit);
        Cvar_Set("fs_expansion", tu_editions[e].expansion);
        tu_ed = e, tu_click = 0;
        TE_Run(tu_editions[e].map);
        T_EQ(te.stage, 31u);
    }
    Cvar_Set("fs_expansion", "0");
}
