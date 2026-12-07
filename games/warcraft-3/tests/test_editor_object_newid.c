/*
 * test_editor_object_newid.c - the id of a new custom object chosen in the new object dialog
 * (games/warcraft-3/editor/ed_object_newid.c, docs/editor/object-new-id.md) with test_editor.h's hand, on the
 * pathing maps in both editions: their war3map.w3u holds h000 and h001, so World Editor's next id is h002. The
 * fixture's WESTRING_CE_BUTTON_ID is "ID-R" and "ID-X".
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_newid.h"

#define TN_ID(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TN_HXFT TN_ID('h', 'X', 'f', 't') /* the fixture's Footman, the base */
#define TN_HGRD TN_ID('h', 'G', 'R', 'D') /* the id the test types */
#define TN_BAD 192 /* the red of the label over an id that cannot be used */
/* The shipped UI\OpenWorkWorkEditStrings.txt's reasons (OWWSTRING_OE_NEWID_*). */
#define TN_FORM "An ID is four letters or digits."
#define TN_HERO "A hero's ID begins with a capital letter, any other unit's with a small one."
#define TN_TAKEN "Another object has this ID."

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved;
} const tn_editions[] = { { "0", 'R', TE_PATHING, "Maps\\Doc\\NewId.w3m" }, { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\NewId.w3x" } };

static uint32_t tn_ed, tn_click, tn_try; /* the running edition; its walk's next click; the next id that is refused */

static cstring_t TN_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tn_editions[tn_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

static objFile_t const *TN_File(void) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.w3u");
    return f ? f->data : NULL;
}

/* The dialog's "ID" label is drawn in red. */
static bool TN_Red(void) {
    teText_t const *t = TE_Find(TN_T("ID-#"));
    return t && t->color.r == TN_BAD && !t->color.g && !t->color.b;
}

/* A click into the id field: on the id it shows. */
static bool TN_ClickId(cstring_t shown) { return TE_Click(shown); }

/* The ids OK must refuse, each with a part of what the status bar then says. */
static struct {
    cstring_t id, why;
} const tn_refused[] = {
    { "hXft", TN_TAKEN }, /* a standard object's */
    { "h001", TN_TAKEN }, /* a custom object's of the map */
    { "hG", TN_FORM },
    { "hG-D", TN_FORM },
    { "HGRD", TN_HERO }, /* a hero's id on a unit that is none */
};

static void TN_Step(void) {
    static cstring_t const walk[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                      "Einheiten-#", "Fußvolk-#", "Bearbeiten-#", "Neues Objekt (Einheit) ...-#", NULL };
    objFile_t const *w3u = TN_File();
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !walk[tn_click]) te.stage += ed.doc.open && ed.dialog == DLG_OBJECT;
        else if (TE_Click(TN_T(walk[tn_click]))) tn_click++;
        break;
    case 1:
        if (!TE_Find(TN_T("ID-#")) || !TE_Find("h002")) break; /* the id World Editor's rule gives, shown */
        T_ASSERT(!TN_Red());
        if (TN_ClickId("h002")) te.stage++;
        break;
    case 2: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 3: TE_Type(tn_refused[tn_try].id), te.stage++; break;
    case 4: {
        teText_t const *why = TE_Find(tn_refused[tn_try].why); /* the reason, in red like the label */
        if (!TN_Red() || !why) break;
        T_ASSERT(why->color.r == TN_BAD && !why->color.g);
        if (TE_Click(TN_T("OK-#"))) te.wait = 2, te.stage++;
        break;
    }
    case 5:
        T_ASSERT(ed.dialog == DLG_OBJECT && !ed.doc.done); /* the dialog stays and nothing is made */
        if (!TN_ClickId(tn_refused[tn_try].id)) break;
        te.stage = ++tn_try < sizeof(tn_refused) / sizeof(*tn_refused) ? 2 : 6;
        break;
    case 6: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 7: TE_Type("hGRD"), te.stage++; break;
    case 8:
        if (TN_Red()) break;
        T_ASSERT(!TE_Find(TN_FORM) && !TE_Find(TN_HERO) && !TE_Find(TN_TAKEN)); /* a free id: no reason shown */
        if (TE_Click(TN_T("OK-#"))) te.stage++;
        break;
    case 9: {
        if (ed.dialog != DLG_NONE || ed.doc.done != 1) break;
        edObj_t const *o = edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL;
        objRecord_t const *r = w3u ? W3_ObjRecord(w3u, TN_HGRD) : NULL;
        T_ASSERT(o && o->custom && o->id == TN_HGRD && o->base == TN_HXFT);
        T_ASSERT(r && r->base == TN_HXFT && ARRAY_COUNT(w3u->custom) == 3);
        uint32_t size = 0;
        TE_RemoveSaved(tn_editions[tn_ed].saved);
        T_ASSERT(Ed_SaveAs(tn_editions[tn_ed].saved));
        uint8_t *saved = TE_ReadSaved(tn_editions[tn_ed].saved, &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *f = W3Map_Find(&doc, "war3map.w3u");
            T_ASSERT(f && f->data && W3_ObjRecord(f->data, TN_HGRD)); /* the game's reader finds the id in the save */
            W3Map_Free(&doc);
        }
        free(saved);
        cstring_t why = "";
        T_ASSERT(!Ed_ObjNewIdFree(w3u, TN_HXFT, TN_HGRD, &why) && !strcmp(why, TN_TAKEN)); /* taken now */
        T_ASSERT(!Ed_ObjNew(TN_HXFT, "Twice", TN_HGRD) && ed.doc.done == 1); /* and the edit itself refuses it */
        T_ASSERT(Ed_ObjNewIdFree(w3u, TN_ID('H', 'p', 'a', 'l'), TN_ID('H', 'G', 'R', 'D'), &why)); /* a hero's */
        T_ASSERT(!Ed_ObjNewIdFree(w3u, TN_ID('H', 'p', 'a', 'l'), TN_ID('h', 'G', 'R', 'E'), &why));
        T_ASSERT(Ed_ObjNew(TN_HXFT, "Next", 0)); /* no id chosen: World Editor's next, as before */
        te.stage++;
        break;
    }
    case 10:
        T_ASSERT(w3u && W3_ObjRecord(w3u, TN_ID('h', '0', '0', '2')) && ARRAY_COUNT(w3u->custom) == 4);
        te.stage++;
        break;
    case 11:
        if (ed.doc.done > 1) { /* back to what was saved: Exit then asks nothing */
            Ed_Undo();
            break;
        }
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_new_object_takes_a_chosen_id) {
    FOR_LOOP(e, 2) {
        TE_Begin(TN_Step);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        tn_ed = e, tn_click = tn_try = 0;
        TE_Run(tn_editions[e].map);
        T_EQ(te.stage, 12u);
    }
    Cvar_Set("fs_expansion", "0");
}
