/*
 * test_editor_objects.c - the Object Editor (games/warcraft-3/editor/ed_object.c, ed_object_ui.c,
 * games/warcraft-3/common/w3_objects.c, docs/editor/object-editor.md) with test_editor.h's hand, on the pathing maps
 * Maps\Editor\Pathing.w3m and .w3x (tools/wc3fixturegen.py pathing, pathing-tft: the custom units h000 and h001, a war3map.wts). The
 * fixture data (resources-src/EditorData) differs per edition and from retail:
 *   - Units\UnitMetaData.slk: unam, unsf, uhpm (1 to 90000, TFT 80000), udty, ubpx and ubpy (Buttonpos's two
 *     elements), upap (buildings only), uspe and ucam (version 1), ilev (version 1) and icla (items only), and
 *     the icons uico (units) and iico (items), both the profile's Art;
 *   - DestructableMetaData.slk bnam, bsuf, bhps, bvar; DoodadMetaData.slk dnam, dvar and dvr1 repeated 3 times;
 *   - UI\UnitEditorData.txt's defenseType, pathingListPrevent and itemClass with fewer choices than retail's (ROC's
 *     divine version 1), The Frozen Throne's file replacing Reign of Chaos's whole;
 *   - UnitBalance.slk's HP, defType and preventPlace (hXft 425 small, TFT 435 medium; hXbl unbuildable, TFT
 *     unbuildable and unwalkable), Buttonpos in the profile files, DestructableData.slk's HP and Doodads.slk's
 *     vertR01 to 03; [ObjectEditorCategories] in WorldEditData.txt and every string tagged with its edition.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TO_TEXTS 8 // edition texts TO_T keeps at once: a step names at most this many
#define TO_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the fixture's Footman, the unit the edits change */
#define TO_H002 MAKEFOURCC('h', '0', '0', '2') /* a new custom unit's id: the map's own h000 and h001 come first */
#define TO_UHPM MAKEFOURCC('u', 'h', 'p', 'm') /* Hit Points */
#define TO_UNAM MAKEFOURCC('u', 'n', 'a', 'm') /* Name */

/* The edition a test runs in: its fs_expansion, the letter its strings end in, the pathing map, its hXft's hit points,
 * its defense type and its hXbl's prevented pathing as the list shows them. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved, edited;
    cstring_t hp, def, prevent;
} const to_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Objects.w3m", "Maps\\Doc\\Edited.w3m", "425", "Klein-R", "Unbebaubar-R" },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Objects.w3x", "Maps\\Doc\\Edited.w3x", "435", "Mittel-X",
      "Unbebaubar-X, Unbegehbar-X" },
};

static uint32_t to_ed; /* the edition of the running test */

static cstring_t TO_T(cstring_t text) {
    static char out[TO_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, to_editions[to_ed].tag, out[next++ % TO_TEXTS], ED_MAX_STRING);
}

/* The text drawn after a field's label: its value. NULL when the label is not drawn. */
static teText_t const *TO_Value(cstring_t label) {
    teText_t const *t = TE_Find(label);
    return t && t + 1 < te.texts + te.num_texts ? t + 1 : NULL;
}

/* A click on the first text drawn as label: the main menu bar's, before the Object Editor's window draws its own. */
static bool TO_ClickFirst(cstring_t label) {
    FOR_LOOP(i, te.num_texts) {
        teText_t const *t = &te.texts[i];
        if (strcmp(t->text, label)) continue;
        TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2);
        return te.release = true;
    }
    return false;
}

/* The Edit menu's Undo after the Footman's hit points became 777: it names the object, the field without its category
 * (docs/editor/object-filter.md), the value it had and has. */
static cstring_t TO_UndoHp(void) {
    static char undo[2 * ED_MAX_STRING];
    snprintf(undo, sizeof(undo), "%s %s -> 777", TO_T("Rückgängig-#: Fußvolk-#: Trefferpunkte-#"), to_editions[to_ed].hp);
    return undo;
}

static bool TO_Is(cstring_t label, cstring_t value) {
    teText_t const *v = TO_Value(label);
    return v && !strcmp(v->text, value);
}

/* The chosen object's fields of its tab, each drawn by its World Editor label (no WESTRING_ key, no category key):
 * how many, 0 when one is not drawn. */
static uint32_t TO_Fields(void) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    uint32_t n = 0;
    T_ASSERT(edoe.sel >= 0);
    FOR_LOOP(f, edoe.sel >= 0 ? ARRAY_COUNT(d->fields) : 0) {
        if (!Ed_ObjFieldShown(&edoe.objs[edoe.sel], &d->fields[f])) continue;
        for (uint32_t l = d->fields[f].repeat ? 1 : 0; l <= d->fields[f].repeat; l++, n++) {
            char label[3 * ED_MAX_STRING];
            Ed_ObjLabel(f, l, label, sizeof(label));
            if (!TE_Find(label) || strstr(label, "WESTRING_") || label[0] == ' ') return 0;
        }
    }
    return n;
}

static objFile_t const *TO_File(cstring_t name) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, name);
    return f ? f->data : NULL;
}

/* The clicks that open the Object Editor through the Module menu and its tree down to an object: the tab (NULL: the
 * one shown), then each node and the object. */
static cstring_t const to_hxft[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                     "Einheiten-#", "Fußvolk-#", NULL };
static uint32_t to_click; /* the next click of the running walk */

/* One click of a walk each frame; true once the walk is done. */
static bool TO_Walk(cstring_t const *walk) {
    if (!walk[to_click]) return true;
    if (TE_Click(TO_T(walk[to_click]))) to_click++;
    return false;
}

/* Each tab in each edition by mouse: the Module menu opens the window, the tree's nodes open to an object and the
 * list shows every field the metadata gives its class by its World Editor name ("Category - Name"), a repeated one
 * once per variation, with the value the tables give: a choice's string, True or False, a number as World Editor
 * writes it. A field of another class (preventPlace, buildings only) shows for a building alone. */
static cstring_t const to_more[] = { "Gebäude-#", "Kaserne-# (Ost-#)", "Gegenstände-Typ-#",
                                     "Standard-Gegenstände-#", "Dauerhaft-#", "Ring-#", "Zerstörbares-Typ-#",
                                     "Standard-Zerstörbare-#", "Holz-#", "Brücke-# (lang-#)", "Doodads-Typ-#",
                                     "Standard-Doodads-#", "Steinbruch-#", "Mauer-#", NULL };

static void TO_StepFields(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TO_Walk(to_hxft)) to_click = 0, te.stage++; break;
    case 1:
        if (!TE_Find(TO_T("Werte-# - Trefferpunkte-#"))) break;
        T_EQ(TO_Fields(), 12u); /* unam unsf uhpm udty ubpx ubpy uico umdl umsl uspa uspe ucam: version 1 fields too */
        T_ASSERT(TE_Find(TO_T("Grafik-# - Modell-#"))); /* umdl, the model field test_editor_model_view.c picks */
        T_ASSERT(TE_Find(TO_T("Grafik-# - Spezialgrafik-#"))); /* uspa, which test_editor_listpick.c picks with umsl */
        T_ASSERT(TO_Is(TO_T("Werte-# - Trefferpunkte-#"), to_editions[to_ed].hp));
        T_ASSERT(TO_Is(TO_T("Kampf-# - Rüstungsart-#"), to_editions[to_ed].def));
        T_ASSERT(TO_Is(TO_T("Text-# - Name-#"), TO_T("Fußvolk-#")));
        T_ASSERT(TO_Is(TO_T("Grafik-# - Knopfposition X-#"), "1"));
        T_ASSERT(TO_Is(TO_T("Grafik-# - Knopfposition Y-#"), "2"));
        T_ASSERT(TO_Is(TO_T("Editor-# - Spezial-#"), TO_T("Falsch-#")));
        T_ASSERT(TE_Find(TO_T("Feld (Einheit)-#")) && TE_Find(TO_T("Wert (Einheit)-#")));
        /* a field row reads "Category - Name": the Outliner's creep camp label (ed_camps.c) also reads "Stufe-R 0" */
        T_ASSERT(!TE_Drawn(TO_T("Platzierung verhindert-#")) && !TE_Drawn(TO_T(" - Stufe-#")));
        te.stage++;
        break;
    case 2: if (TO_Walk(to_more) || to_more[to_click] == to_more[2]) te.stage++; break;
    case 3:
        if (!TE_Find(TO_T("Wegfindung-# - Platzierung verhindert-#"))) break;
        T_EQ(TO_Fields(), 13u);
        T_ASSERT(TO_Is(TO_T("Wegfindung-# - Platzierung verhindert-#"), to_editions[to_ed].prevent));
        te.stage++;
        break;
    case 4: if (TO_Walk(to_more) || to_more[to_click] == to_more[6]) te.stage++; break;
    case 5:
        if (!TE_Find(TO_T("Werte-# - Klasse-#"))) break;
        T_EQ(TO_Fields(), 6u); /* unam ubpx ubpy iico ilev icla */
        T_ASSERT(TO_Is(TO_T("Werte-# - Klasse-#"), TO_T("Dauerhaft-#")) && TO_Is(TO_T("Werte-# - Stufe-#"), "2"));
        T_ASSERT(TO_Is(TO_T("Grafik-# - Knopfposition X-#"), "3") && TE_Find(TO_T("Feld (Gegenstand)-#")));
        T_ASSERT(!TE_Drawn(TO_T("Trefferpunkte-#")));
        te.stage++;
        break;
    case 6: if (TO_Walk(to_more) || to_more[to_click] == to_more[10]) te.stage++; break;
    case 7:
        if (!TE_Find(TO_T("Werte-# - Trefferpunkte-#"))) break;
        T_EQ(TO_Fields(), 4u);
        T_ASSERT(TO_Is(TO_T("Werte-# - Trefferpunkte-#"), to_ed ? "260.00" : "250.00"));
        T_ASSERT(TO_Is(TO_T("Text-# - Editor-Suffix-#"), TO_T("(lang-#)")));
        te.stage++;
        break;
    case 8: if (TO_Walk(to_more)) te.stage++; break;
    case 9:
        if (!TE_Find(TO_T("Grafik-# - Vertex Rot-# <Variante 2-#>"))) break;
        T_EQ(TO_Fields(), 5u); /* dnam dvar and dvr1's three variations */
        T_ASSERT(TO_Is(TO_T("Grafik-# - Vertex Rot-# <Variante 2-#>"), to_ed ? "190" : "200"));
        T_ASSERT(TO_Is(TO_T("Text-# - Name-#"), TO_T("Mauer-#")));
        T_ASSERT(TO_Is(TO_T("Grafik-# - Varianten-#"), to_ed ? "5" : "2"));
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty()); /* looking is no edit */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_shows_every_field_by_its_world_editor_name) {
    FOR_LOOP(e, 2) {
        TE_Begin(TO_StepFields);
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e, to_click = 0;
        TE_Run(to_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* By mouse and keyboard in each edition, on hXft: Enter modifies the chosen field (Hit Points to 777), one edit named
 * Object Editor in the main Edit menu; Undo takes the map back to its bytes (no war3map.w3u), Redo brings it again;
 * the window's Edit menu resets the field. Ctrl+C and Ctrl+V make a custom copy (h000, its name the base's), Delete
 * deletes it; New makes another named in the dialog, its name in war3map.wts; the Unit palette lists it. A save holds
 * the custom unit; every edit undone, a save is the map as read. */
static void TO_StepEdit(void) {
    cstring_t const hp = TO_T("Werte-# - Trefferpunkte-#");
    objFile_t const *w3u = TO_File("war3map.w3u");
    switch (te.stage) {
    case 0: if (ed.doc.open && TO_Walk(to_hxft)) te.stage++; break;
    case 1: if (TE_Click(hp)) te.stage++; break;
    case 2: if (edoe.field >= 0) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 3:
        if (ed.dialog != DLG_OBJECT || !TE_Find(TO_T("Einheit-Wert - Werte-# - Trefferpunkte-#-#"))) break;
        T_ASSERT(TE_Find(TO_T("Zahl eingeben:-#")) && TE_Find(to_editions[to_ed].hp));
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 4: TE_Type("777"), te.stage++; break;
    case 5: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 6: {
        if (ed.dialog != DLG_NONE || !TO_Is(hp, "777")) break;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_OBJECTS && w3u);
        objMod_t const *m = w3u ? W3_ObjMod(W3_ObjRecord(w3u, TO_HXFT), TO_UHPM, 0) : NULL;
        T_ASSERT(m && m->type == OBJ_INT && m->value.i == 777);
        teText_t const *v = TO_Value(hp);
        T_ASSERT(v && v->color.r == 192 && v->color.g == 0 && v->color.b == 192); /* a changed value */
        if (TO_ClickFirst(TO_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 7: if (TE_Click(TO_UndoHp())) te.stage++; break;
    case 8:
        if (ed.doc.done) break;
        T_ASSERT(w3u && !W3_ObjRecord(w3u, TO_HXFT) && TO_Is(hp, to_editions[to_ed].hp));
        TE_RemoveSaved(to_editions[to_ed].saved);
        T_ASSERT(Ed_SaveAs(to_editions[to_ed].saved));
        T_ASSERT(TE_SameAs(to_editions[to_ed].saved, to_editions[to_ed].map));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 9: if (ed.doc.done && TO_Is(hp, "777") && TE_Click(hp)) te.stage++; break;
    case 10: if (TE_Click(TO_T("Bearbeiten-#"))) te.stage++; break;
    case 11: if (TE_Click(TO_T("Feld zurücksetzen-#"))) te.stage++; break;
    case 12:
        if (!TO_Is(hp, to_editions[to_ed].hp)) break;
        T_ASSERT(ed.doc.done == 2 && w3u && !W3_ObjRecord(w3u, TO_HXFT)); /* its last modification gone, the record */
        TE_Key(SDLK_c, KMOD_LCTRL), te.stage++;
        break;
    case 13: TE_Key(SDLK_v, KMOD_LCTRL), te.stage++; break;
    case 14: {
        if (ed.doc.done != 3) break;
        edObj_t const *o = edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL;
        T_ASSERT(o && o->custom && o->id == TO_H002 && o->base == TO_HXFT);
        T_ASSERT(w3u && ARRAY_COUNT(w3u->custom) == 3 && TE_Find(TO_T("Eigene Einheiten-#")));
        T_ASSERT(o && !strcmp(o->name, TO_T("Fußvolk-#")));
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    }
    case 15:
        if (ed.doc.done != 4) break;
        T_ASSERT(w3u && ARRAY_COUNT(w3u->custom) == 2 && edoe.sel < 0);
        if (TE_Click(TO_T("Fußvolk-#"))) te.stage++;
        break;
    case 16: if (edoe.sel >= 0 && TE_Click(TO_T("Bearbeiten-#"))) te.stage++; break;
    case 17: if (TE_Click(TO_T("Neues Objekt (Einheit) ...-#"))) te.stage++; break;
    case 18:
        if (!TE_Find(TO_T("Eigenes Objekt (Einheit)-#")) || !TE_Find(TO_T("Basis-Einheit:-#"))) break;
        T_ASSERT(TE_Find(TO_T("Name-#")) && !strcmp(edoe.value, TO_T("Fußvolk-#")));
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 19: TE_Type(TO_T("Neu-#")), te.stage++; break;
    case 20: if (!strcmp(edoe.value, TO_T("Neu-#")) && TE_Click(TO_T("OK-#"))) te.stage++; break;
    case 21: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 5) break;
        edObj_t const *o = edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL;
        objRecord_t const *r = w3u ? W3_ObjRecord(w3u, TO_H002) : NULL;
        objMod_t const *m = W3_ObjMod(r, TO_UNAM, 0);
        T_ASSERT(o && o->custom && !strcmp(o->name, TO_T("Neu-#")) && TE_Find(TO_T("Neu-#")));
        T_ASSERT(m && m->type == OBJ_STRING && m->value.s && !strncmp(m->value.s, "TRIGSTR_", 8));
        bool listed = false;
        FOR_EACH_ARRAY(edUnitObj_t, u, edu.objects)
            listed |= u->b.value == TO_H002 && !strcmp(u->b.text, TO_T("Neu-#"));
        T_ASSERT(listed);
        te.stage++;
        break;
    }
    case 22:
        if (ed.doc.done) {
            TE_Key(SDLK_z, KMOD_LCTRL);
            break;
        }
        T_ASSERT(w3u && ARRAY_COUNT(w3u->custom) == 2 && !W3_ObjRecord(w3u, TO_HXFT));
        TE_RemoveSaved(to_editions[to_ed].saved);
        T_ASSERT(Ed_SaveAs(to_editions[to_ed].saved));
        T_ASSERT(TE_SameAs(to_editions[to_ed].saved, to_editions[to_ed].map));
        te.stage++;
        break;
    case 23: {
        if (ed.doc.done < 5) {
            TE_Key(SDLK_y, KMOD_LCTRL);
            break;
        }
        T_ASSERT(w3u && ARRAY_COUNT(w3u->custom) == 3 && TE_Find(TO_T("Neu-#")));
        TE_RemoveSaved(to_editions[to_ed].edited);
        T_ASSERT(Ed_SaveAs(to_editions[to_ed].edited));
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved(to_editions[to_ed].edited, &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *f = W3Map_Find(&doc, "war3map.w3u");
            w3MapFile_t const *t = W3Map_Find(&doc, "war3map.wts");
            objFile_t const *got = f ? f->data : NULL;
            objMod_t const *m = got ? W3_ObjMod(W3_ObjRecord(got, TO_H002), TO_UNAM, 0) : NULL;
            T_ASSERT(got && ARRAY_COUNT(got->custom) == 3 && got->custom[2].base == TO_HXFT);
            T_ASSERT(m && t && t->data && !strcmp(W3_TextOf(t->data, m->value.s), TO_T("Neu-#")));
            W3Map_Free(&doc);
        }
        free(saved);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    }
}

TEST(editor, object_editor_edits_are_undoable_and_save_as_world_editor_does) {
    FOR_LOOP(e, 2) {
        TE_Begin(TO_StepEdit);
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e, to_click = 0;
        TE_Run(to_editions[e].map);
        T_EQ(te.stage, 24u);
    }
    Cvar_Set("fs_expansion", "0");
}
