/*
 * test_editor_object_limits.c - the Object Editor's limits made visible and the edit without them
 * (games/warcraft-3/editor/ed_object_limits.c, ed_object.c's Ed_ObjLimits and Ed_ObjSet, docs/editor/object-limits.md)
 * with test_editor.h's hand, on the pathing maps. The fixture's Units\UnitMetaData.slk limits uhpm to 1 to 90000 in
 * Reign of Chaos and 1 to 80000 in The Frozen Throne, values no retail table has; unam is a text and has no limits.
 * The editor's own strings come from the shipped UI\OpenWorkWorkEditStrings.txt.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TL_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the fixture's Footman */
#define TL_UHPM MAKEFOURCC('u', 'h', 'p', 'm') /* Hit Points */
#define TL_FREE "Modify Field Without Limits..." /* OWWSTRING_OE_MODIFYUNBOUNDED */

/* The edition a test runs in: its fs_expansion, its strings' tag, its map, uhpm's upper limit and the limits as the
 * dialog names them. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, max, limits;
} const tl_editions[] = {
    { "0", 'R', TE_PATHING, "90000", "(1 to 90000)" },
    { "1", 'X', TE_PATHING_TFT, "80000", "(1 to 80000)" },
};

static uint32_t tl_ed, tl_click; /* the edition of the running test; the next click of its walk */

static cstring_t TL_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tl_editions[tl_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

/* Whether the field list shows value after the Hit Points label. */
static bool TL_Hp(cstring_t value) {
    teText_t const *t = TE_Find(TL_T("Werte-# - Trefferpunkte-#"));
    return t && t + 1 < te.texts + te.num_texts && !strcmp(t[1].text, value);
}

/* The map's stored hit points of hXft; 0 when the map holds no modification. */
static int32_t TL_Stored(void) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.w3u");
    objMod_t const *m = f && f->data ? W3_ObjMod(W3_ObjRecord(f->data, TL_HXFT), TL_UHPM, 0) : NULL;
    return m ? m->value.i : 0;
}

/* The value dialog is open on Hit Points and names limits beside World Editor's message. */
static bool TL_Dialog(cstring_t limits) {
    if (ed.dialog != DLG_OBJECT || !TE_Find(TL_T("Einheit-Wert - Werte-# - Trefferpunkte-#-#"))) return false;
    teText_t const *msg = TE_Find(TL_T("Zahl eingeben:-#")), *lim = TE_Find(limits), *val = NULL;
    FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, edoe.value)) val = &te.texts[i]; /* the dialog draws last */
    T_ASSERT(msg && lim && val);
    if (!msg || !lim || !val) return true;
    float const right = msg->rect.x + msg->rect.w; /* a left text's rect is its whole part: Msg_Size wide */
    T_ASSERT(lim->rect.y == msg->rect.y && lim->rect.x > msg->rect.x + msg->rect.w / 2); /* the same line's right */
    T_ASSERT(lim->rect.x + lim->rect.w <= right && lim->rect.x + lim->rect.w > right - TE_SLOP);
    T_ASSERT(val->rect.y >= msg->rect.y + msg->rect.h); /* the field is under the message, not over it */
    return true;
}

/* On hXft's Hit Points in each edition: Enter's dialog names the metadata's limits and a value past them is put to
 * the limit in the field, which a second Enter takes; Shift+Enter's names none and keeps what was typed; the window's
 * Edit menu has the edit without limits as an item with its key, which takes a negative number; a Shift double click
 * opens it too. On the name, a text, the item is grey and Shift+Enter opens nothing. */
static void TL_Step(void) {
    static cstring_t const walk[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                      "Einheiten-#", "Fußvolk-#", "Werte-# - Trefferpunkte-#", NULL };
    char key[2 * ED_MAX_STRING];
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !walk[tl_click]) te.stage += ed.doc.open && edoe.field >= 0;
        else if (TE_Click(TL_T(walk[tl_click]))) tl_click++;
        break;
    case 1: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 2: if (TL_Dialog(tl_editions[tl_ed].limits)) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 3: TE_Type("999999"), te.stage++; break;
    case 4: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 5: /* past the limit: the limit goes into the field first, nothing is set, and Return again takes it */
        if (ed.dialog != DLG_OBJECT || strcmp(edoe.value, tl_editions[tl_ed].max)) break;
        T_EQ(TL_Stored(), 0);
        SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYUP, .state = SDL_RELEASED, .keysym = { .sym = SDLK_RETURN } } });
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 6:
        if (ed.dialog != DLG_NONE || !TL_Hp(tl_editions[tl_ed].max)) break;
        T_EQ(TL_Stored(), atoi(tl_editions[tl_ed].max)); /* past the limit: the limit */
        TE_Key(SDLK_RETURN, KMOD_LSHIFT), te.stage++;
        break;
    case 7: if (TL_Dialog("(no limits)")) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 8: TE_Type("999999"), te.stage++; break;
    case 9: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 10:
        if (ed.dialog != DLG_NONE || !TL_Hp("999999")) break;
        T_EQ(TL_Stored(), 999999);
        if (TE_Click(TL_T("Bearbeiten-#"))) te.stage++;
        break;
    case 11:
        if (!TE_Find(TL_FREE)) break;
        snprintf(key, sizeof(key), "%s", TL_T("UMSCH-#+"));
        T_ASSERT(TE_Drawn(key) && !TE_Grey(TL_FREE)); /* its key beside it: World Editor's name of Shift */
        if (TE_Click(TL_FREE)) te.stage++;
        break;
    case 12: if (TL_Dialog("(no limits)")) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 13: TE_Type("-5"), te.stage++; break;
    case 14: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 15: {
        if (ed.dialog != DLG_NONE || !TL_Hp("-5")) break;
        T_EQ(TL_Stored(), -5);
        teText_t const *t = TE_Find(TL_T("Werte-# - Trefferpunkte-#"));
        SDL_SetModState(KMOD_LSHIFT);
        TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_LEFT, 2); /* a double click's second */
        te.release = true, te.stage++;
        break;
    }
    case 16:
        if (!TL_Dialog("(no limits)")) break;
        SDL_SetModState(KMOD_NONE);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 17: if (ed.dialog == DLG_NONE && TE_Click(TL_T("Text-# - Name-#"))) te.stage++; break;
    case 18: TE_Key(SDLK_RETURN, KMOD_LSHIFT), te.stage++; break;
    case 19:
        T_ASSERT(ed.dialog == DLG_NONE); /* a text has no limits to lift */
        if (TE_Click(TL_T("Bearbeiten-#"))) te.stage++;
        break;
    case 20:
        if (!TE_Find(TL_FREE)) break;
        T_ASSERT(TE_Grey(TL_FREE));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 21:
        if (ed.doc.done) {
            Ed_Undo();
            break;
        }
        T_EQ(TL_Stored(), 0);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_names_a_fields_limits_and_edits_without_them) {
    FOR_LOOP(e, 2) {
        TE_Begin(TL_Step);
        Cvar_Set("fs_expansion", tl_editions[e].expansion);
        tl_ed = e, tl_click = 0;
        TE_Run(tl_editions[e].map);
        T_EQ(te.stage, 22u);
    }
    Cvar_Set("fs_expansion", "0");
}
