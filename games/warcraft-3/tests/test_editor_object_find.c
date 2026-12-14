/*
 * test_editor_object_find.c - the Object Editor's raw data view and Find, ed_state's Object Editor keys and a map's
 * custom unit in the Unit palette (games/warcraft-3/editor/ed_object_find.c, docs/editor/object-find.md), with
 * test_editor.h's hand on the pathing maps Maps\Editor\Pathing.w3m and .w3x. Their war3map.w3u (tools/wc3fixturegen.py
 * generate_pathing) holds the custom h001 of the fixture's Footman hXft with a name (Wache-R, Wache-X) and an icon
 * (BTNWache-R.blp, -X) no table has. The fixture data (resources-src/EditorData) gives [FindDialog] sizes of its own
 * per edition, the menu and dialog strings tagged with the edition, and UnitMetaData.slk the icon fields uico and iico.
 */
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TF_TEXTS 8     // edition texts TF_T keeps at once: a step names at most this many
#define TF_STATE 2304  // bytes; ed_state's line with the Object Editor's keys (ed_control.c's ED_STATE_LINE)
#define TF_DRAWN 24    // bytes; the least of a long value the list must draw: "ReplaceableTextures\CommandB"
#define TF_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the fixture's Footman */
#define TF_HXBL MAKEFOURCC('h', 'X', 'b', 'l') /* its Barracks, the first object with "er" in its name */
#define TF_HXCA MAKEFOURCC('h', 'X', 'c', 'a') /* its Knight (campaign), the second */
#define TF_HXSP MAKEFOURCC('h', 'X', 's', 'p') /* its Sheep */
#define TF_H001 MAKEFOURCC('h', '0', '0', '1') /* the map's custom unit of hXft */
#define TF_UICO MAKEFOURCC('u', 'i', 'c', 'o') /* a unit's icon */

/* The edition a test runs in: its fs_expansion, the letter its strings end in, the pathing map, its hXft's hit points
 * and its defense type as the tables hold it. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, hp, def;
} const tf_editions[] = {
    { "0", 'R', TE_PATHING, "425", "small" },
    { "1", 'X', TE_PATHING_TFT, "435", "medium" },
};

static uint32_t tf_ed;    /* the edition of the running test */
static uint32_t tf_click; /* the next click of the running walk */

static cstring_t TF_T(cstring_t text) {
    static char out[TF_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tf_editions[tf_ed].tag, out[next++ % TF_TEXTS], ED_MAX_STRING);
}

/* Whether the text drawn after a field's label, its value, is value. */
static bool TF_Is(cstring_t label, cstring_t value) {
    teText_t const *t = TE_Find(label);
    return t && t + 1 < te.texts + te.num_texts && !strcmp(t[1].text, value);
}

/* Whether the text drawn after a field's label is value as far as its column has room: Nuklear cuts a text at the
 * widget's width, and an icon's path is longer than the value column. At least TF_DRAWN bytes of it must show. */
static bool TF_Begins(cstring_t label, cstring_t value) {
    teText_t const *t = TE_Find(label);
    size_t const n = t && t + 1 < te.texts + te.num_texts ? strlen(t[1].text) : 0;
    return n >= TF_DRAWN && !strncmp(t[1].text, value, n);
}

/* One click of a walk each frame; true once the walk is done. */
static bool TF_Walk(cstring_t const *walk) {
    if (!walk[tf_click]) return true;
    if (TE_Click(TF_T(walk[tf_click]))) tf_click++;
    return false;
}

/* ed_state's line has the part. */
static bool TF_State(cstring_t part) {
    char state[TF_STATE];
    Ed_StateLine(state, sizeof(state));
    if (!strstr(state, part)) fprintf(stderr, "ed_state lacks '%s': %s\n", part, state);
    return strstr(state, part) != NULL;
}

static uint32_t TF_SelId(void) { return edoe.sel >= 0 ? edoe.objs[edoe.sel].id : 0; }

static cstring_t const tf_open[] = { "Modul-#", "Objekt-Editor-#", NULL };
static cstring_t const tf_hxft[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                     "Einheiten-#", "Fußvolk-#", NULL };

/* Ctrl+D shows raw data: the tree's objects as "id (name)", each field as "id (label)" with the value the tables or
 * the map hold (a choice's data, a bool's 0 or 1), the new object dialog's bases with their ids; the window's View
 * menu takes it back. ed_state names the tab, the chosen object and field, the field's value and the view. Looking is
 * no edit. */
static void TF_StepRaw(void) {
    cstring_t const hp = TF_T("Werte-# - Trefferpunkte-#"), raw_hp = TF_T("uhpm (Werte-# - Trefferpunkte-#)");
    char want[ED_MAX_STRING];
    switch (te.stage) {
    case 0: if (ed.doc.open && TF_Walk(tf_hxft)) te.stage++; break;
    case 1:
        if (!TE_Find(hp)) break;
        T_ASSERT(TF_State(" oe=units oe_raw=0 oe_object=hXft oe_field=none"));
        if (TE_Click(hp)) te.stage++;
        break;
    case 2:
        if (edoe.field < 0) break;
        snprintf(want, sizeof(want), " oe=units oe_raw=0 oe_object=hXft oe_field=uhpm oe_value=\"%s\"",
                 tf_editions[tf_ed].hp);
        T_ASSERT(TF_State(want));
        TE_Key(SDLK_d, KMOD_LCTRL), te.stage++;
        break;
    case 3:
        if (!TE_Find(raw_hp)) break;
        T_ASSERT(TE_Find(TF_T("hXft (Fußvolk-#)")) && !TE_Find(hp));
        T_ASSERT(TF_Is(raw_hp, tf_editions[tf_ed].hp));
        T_ASSERT(TF_Is(TF_T("udty (Kampf-# - Rüstungsart-#)"), tf_editions[tf_ed].def));
        T_ASSERT(TF_Is(TF_T("uspe (Editor-# - Spezial-#)"), "0"));
        T_ASSERT(TF_Is(TF_T("unam (Text-# - Name-#)"), TF_T("Fußvolk-#")));
        T_ASSERT(TF_State(" oe=units oe_raw=1 oe_object=hXft oe_field=uhpm "));
        if (TE_Click(TF_T("Bearbeiten-#"))) te.stage++;
        break;
    case 4: if (TE_Click(TF_T("Neues Objekt (Einheit) ...-#"))) te.stage++; break;
    case 5:
        if (!TE_Find(TF_T("Eigenes Objekt (Einheit)-#"))) break;
        T_ASSERT(TE_Find(TF_T("hXbl (Kaserne-# (Ost-#))")) && TE_Find(TF_T("HXhe (Held-#)")));
        T_STREQ(edoe.value, TF_T("Fußvolk-#")); /* the new object's name is no raw text */
        if (TE_Click(TF_T("Abbrechen-#"))) te.stage++;
        break;
    case 6: if (ed.dialog == DLG_NONE && TE_Click(TF_T("Ansicht-#"))) te.stage++; break;
    case 7: if (TE_Click(TF_T("Werte als Rohdaten-#"))) te.stage++; break;
    case 8:
        if (!TE_Find(hp)) break;
        T_ASSERT(!TE_Find(raw_hp) && TE_Find(TF_T("Fußvolk-#")) && !TE_Find(TF_T("hXft (Fußvolk-#)")));
        T_ASSERT(TF_Is(TF_T("Kampf-# - Rüstungsart-#"), tf_ed ? TF_T("Mittel-#") : TF_T("Klein-#")));
        T_ASSERT(TF_State(" oe=units oe_raw=0 oe_object=hXft oe_field=uhpm "));
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_shows_raw_data_and_ed_state_names_object_and_field) {
    FOR_LOOP(e, 2) {
        TE_Begin(TF_StepRaw);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        tf_ed = e, tf_click = 0;
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The tab's object from index from on, step by step (wrapping), whose name holds text without regard to case; -1
 * when none does. The tree lists the objects in this order. */
static int32_t TF_Match(cstring_t text, int32_t from, int32_t step) {
    int32_t const n = (int32_t)ARRAY_COUNT(edoe.objs);
    size_t const len = strlen(text);
    FOR_LOOP(k, (uint32_t)n) {
        int32_t const i = ((from + step * (int32_t)k) % n + n) % n;
        for (cstring_t s = edoe.objs[i].name; *s; s++) if (!strncasecmp(s, text, len)) return i;
    }
    return -1;
}

/* Ctrl+Shift+F (Ctrl+F filters the field list) asks for a text in [FindDialog] with World Editor's strings; Enter
 * chooses the first object of the tab whose name holds it, whatever its case, and opens the tree down to it; Ctrl+G
 * and the Edit menu's Find Next choose the next one, Ctrl+Shift+G the one before. With the case box ticked "wache" finds nothing and the choice stays; "Wache"
 * finds the map's custom unit, which raw data shows as "h001:hXft (Wache)". In raw data an id finds its object. */
static void TF_StepFind(void) {
    int32_t const first = ARRAY_COUNT(edoe.objs) ? TF_Match("er", 0, 1) : -1;
    int32_t const second = first >= 0 ? TF_Match("er", first + 1, 1) : -1;
    switch (te.stage) {
    case 0: if (ed.doc.open && TF_Walk(tf_open)) te.stage++; break;
    case 1: if (TE_Find(TF_T("Standard-Einheiten-#"))) TE_Key(SDLK_f, KMOD_LCTRL | KMOD_LSHIFT), te.stage++; break;
    case 2:
        if (ed.dialog != DLG_OBJECT || !TE_Find(TF_T("Objekt suchen-#"))) break;
        T_ASSERT(TE_Find(TF_T("Suchtext:-#")) && TE_Find(TF_T("Groß und klein-#")));
        TE_Type("ER"), te.stage++;
        break;
    case 3: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 4:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(first >= 0 && second > first && edoe.sel == first);
        T_EQ(TF_SelId(), (uint32_t)TF_HXBL);
        T_ASSERT(TE_Find(TF_T("Kaserne-# (Ost-#)")) && TE_Find(TF_T("Gebäude-#"))); /* the nodes above it opened */
        T_ASSERT(TF_State(" oe_object=hXbl "));
        TE_Key(SDLK_g, KMOD_LCTRL), te.stage++;
        break;
    case 5:
        T_ASSERT(edoe.sel == second);
        T_EQ(TF_SelId(), (uint32_t)TF_HXCA);
        T_ASSERT(TE_Find(TF_T("Ritter-#")));
        TE_Key(SDLK_g, KMOD_LCTRL | KMOD_LSHIFT), te.stage++;
        break;
    case 6:
        T_EQ(TF_SelId(), (uint32_t)TF_HXBL);
        if (TE_Click(TF_T("Bearbeiten-#"))) te.stage++;
        break;
    case 7: if (TE_Click(TF_T("Nächstes suchen-#"))) te.stage++; break;
    case 8: if (TF_SelId() == TF_HXCA) TE_Key(SDLK_f, KMOD_LCTRL | KMOD_LSHIFT), te.stage++; break;
    case 9:
        if (ed.dialog != DLG_OBJECT) break;
        T_STREQ(edoe.value, "ER"); /* the dialog keeps the last text */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 10: TE_Type("wache"), te.stage++; break;
    case 11: if (TE_Click(TF_T("Groß und klein-#"))) te.stage++; break;
    case 12: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 13:
        if (ed.dialog != DLG_NONE) break;
        T_EQ(TF_SelId(), (uint32_t)TF_HXCA); /* nothing found: the choice stays */
        TE_Key(SDLK_f, KMOD_LCTRL | KMOD_LSHIFT), te.stage++;
        break;
    case 14: if (ed.dialog == DLG_OBJECT) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 15: TE_Type("Wache"), te.stage++; break;
    case 16: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 17:
        if (ed.dialog != DLG_NONE) break;
        T_EQ(TF_SelId(), (uint32_t)TF_H001);
        T_ASSERT(TE_Find(TF_T("Wache-#")) && TE_Find(TF_T("Eigene Einheiten-#")));
        TE_Key(SDLK_d, KMOD_LCTRL), te.stage++;
        break;
    case 18:
        if (!TE_Find(TF_T("h001:hXft (Wache-#)"))) break;
        /* the fixture data lacks the icon, so its path carries the broken-path mark (docs/editor/asset-check.md) */
        T_ASSERT(TF_Begins(TF_T("uico (Grafik-# - Symbol-#)"), TF_T("ReplaceableTextures\\CommandButtons\\BTNWache-#.blp (not found)")));
        TE_Key(SDLK_f, KMOD_LCTRL | KMOD_LSHIFT), te.stage++;
        break;
    case 19: if (ed.dialog == DLG_OBJECT) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 20: TE_Type("hXsp"), te.stage++; break;
    case 21: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 22:
        if (ed.dialog != DLG_NONE) break;
        T_EQ(TF_SelId(), (uint32_t)TF_HXSP);
        T_ASSERT(TE_Find(TF_T("hXsp (Schaf-#)")) && ed.doc.count == 0);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_find_chooses_the_objects_whose_names_match) {
    FOR_LOOP(e, 2) {
        TE_Begin(TF_StepFind);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        tf_ed = e, tf_click = 0;
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, 23u);
    }
    Cvar_Set("fs_expansion", "0");
}

static edUnitObj_t const *TF_Listed(uint32_t id) {
    FOR_EACH_ARRAY(edUnitObj_t, u, edu.objects) if (u->b.value == id) return u;
    return NULL;
}

static cstring_t const tf_units[] = { "Ebene-#", "Einheiten-#", NULL };

/* The Unit palette lists the map's custom unit under its own name with its own icon, drawn and chosen by a click;
 * ed_state has no Object Editor keys while that window is closed. The icon changed in the object data changes in the
 * palette, the unit still chosen, and Undo brings the map's back. */
static void TF_StepPalette(void) {
    edUnitObj_t const *u = ed.doc.open ? TF_Listed(TF_H001) : NULL;
    char icon[MAX_PATHLEN], state[TF_STATE];
    float x, y;
    snprintf(icon, sizeof(icon), "%s", TF_T("ReplaceableTextures\\CommandButtons\\BTNWache-#.blp"));
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_StateLine(state, sizeof(state));
        T_ASSERT(!strstr(state, " oe"));
        T_ASSERT(u && u->base == TF_HXFT);
        T_STREQ(u ? u->b.text : "", TF_T("Wache-#"));
        T_STREQ(u ? u->b.icon : "", icon);
        te.stage++;
        break;
    case 1: if (TF_Walk(tf_units)) te.stage++; break;
    case 2:
        if (!TE_Find(TF_T("Einheiten-Palette-#")) || !TE_Icon(TF_T("BTNWache-#.blp"), &x, &y)) break;
        T_ASSERT(TE_Icon(TF_T("BTNTesthXft-#.blp"), &x, &y)); /* its base keeps its own beside it */
        TE_Icon(TF_T("BTNWache-#.blp"), &x, &y);
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 3: {
        if (edu.object < 0) break;
        T_EQ(edu.objects[edu.object].b.value, (uint32_t)TF_H001);
        T_ASSERT(TF_State(" object=h001 "));
        edObj_t const o = { .id = TF_H001, .base = TF_HXFT, .custom = true, .use = W3O_USE_UNIT };
        w3ObjField_t const *f = W3_ObjField(&edoe.data[W3O_UNITS], TF_UICO);
        T_ASSERT(f && edoe.tab == W3O_UNITS);
        T_ASSERT(f && Ed_ObjSetField(&o, f, 0, "ReplaceableTextures\\CommandButtons\\BTNNeu.blp"));
        te.stage++;
        break;
    }
    case 4:
        if (!TE_Icon("BTNNeu.blp", &x, &y)) break;
        T_ASSERT(!TE_Icon(TF_T("BTNWache-#.blp"), &x, &y) && u && edu.object >= 0);
        T_STREQ(u ? u->b.icon : "", "ReplaceableTextures\\CommandButtons\\BTNNeu.blp");
        T_EQ(edu.object >= 0 ? edu.objects[edu.object].b.value : 0, (uint32_t)TF_H001);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 5:
        if (ed.doc.done || !TE_Icon(TF_T("BTNWache-#.blp"), &x, &y)) break;
        T_STREQ(u ? u->b.icon : "", icon);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, unit_palette_shows_a_custom_unit_by_its_own_name_and_icon) {
    FOR_LOOP(e, 2) {
        TE_Begin(TF_StepPalette);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        tf_ed = e, tf_click = 0;
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}
