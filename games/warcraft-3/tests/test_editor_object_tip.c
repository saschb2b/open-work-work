/*
 * test_editor_object_tip.c - the preview of a text with the game's codes under the Object Editor's value dialog
 * (games/warcraft-3/editor/ed_object_tip.c, docs/editor/object-tooltip-preview.md) with test_editor.h's hand, on the
 * pathing maps in both editions: the fixture Footman's name edited.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TT_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the fixture's Footman */
#define TT_UNAM MAKEFOURCC('u', 'n', 'a', 'm') /* Name */

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tt_editions[] = { { "0", 'R', TE_PATHING }, { "1", 'X', TE_PATHING_TFT } };

#define TT_TEXT "|c00ff8000Gold|r and |CFF0000FFblue|R|Nnext |cff12" /* what the test types into the name */

static uint32_t tt_ed, tt_click; /* the edition of the running test; the next click of its walk */
static cstring_t tt_typing;      /* what is left to type of TT_TEXT */

static cstring_t TT_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tt_editions[tt_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

/* The last text drawn as text (the preview draws after the dialog) in colour r, g, b; NULL when none is. */
static teText_t const *TT_Word(cstring_t text, uint8_t r, uint8_t g, uint8_t b) {
    teText_t const *hit = NULL;
    FOR_LOOP(i, te.num_texts) {
        teText_t const *t = &te.texts[i];
        if (!strcmp(t->text, text) && t->color.r == r && t->color.g == g && t->color.b == b) hit = t;
    }
    return hit;
}

/* The name's dialog shows no preview for a text without a code; typed with codes, each part is drawn in its colour
 * (the alpha ignored, |r back to white, capitals as well), |n begins a line, a code half typed is text; a number's
 * dialog shows none; the text is stored as typed. */
static void TT_Step(void) {
    static cstring_t const walk[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                      "Einheiten-#", "Fußvolk-#", "Text-# - Name-#", NULL };
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !walk[tt_click]) te.stage += ed.doc.open && edoe.field >= 0;
        else if (TE_Click(TT_T(walk[tt_click]))) tt_click++;
        break;
    case 1: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 2: if (ed.dialog == DLG_OBJECT) TE_Key(SDLK_END, 0), te.stage++; break; /* the old name, selected, unselected */
    case 3:
        T_ASSERT(!TT_Word(TT_T("Fußvolk-#"), 255, 255, 255)); /* no code: no preview */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 4: tt_typing = TT_TEXT, te.stage++; break;
    case 5: te.stage += TE_TypeLines(&tt_typing); break;
    case 6: {
        teText_t const *gold = TT_Word("Gold", 255, 128, 0), *and = TT_Word("and ", 255, 255, 255);
        teText_t const *blue = TT_Word("blue", 0, 0, 255), *next = TT_Word("next ", 255, 255, 255);
        T_ASSERT(gold && and && blue && next && TT_Word("|cff12", 255, 255, 255));
        if (!gold || !and || !blue || !next) break;
        T_ASSERT(and->rect.y == gold->rect.y && and->rect.x >= gold->rect.x + gold->rect.w - TE_SLOP);
        T_ASSERT(blue->rect.y == gold->rect.y && next->rect.y > gold->rect.y && next->rect.x == gold->rect.x);
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    }
    case 7: {
        if (ed.dialog != DLG_NONE) break;
        w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.w3u"), *t = W3Map_Find(&ed.doc.map, "war3map.wts");
        objMod_t const *m = f && f->data ? W3_ObjMod(W3_ObjRecord(f->data, TT_HXFT), TT_UNAM, 0) : NULL;
        T_ASSERT(m && t && t->data);
        if (m && t && t->data) T_STREQ(W3_TextOf(t->data, m->value.s), TT_TEXT);
        T_ASSERT(!TT_Word("Gold", 255, 128, 0)); /* the dialog closed: the preview with it */
        if (TE_Click(TT_T("Werte-# - Trefferpunkte-#"))) te.stage++;
        break;
    }
    case 8: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 9: if (ed.dialog == DLG_OBJECT) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 10: TE_Type("|cffff0000No"), te.stage++; break;
    case 11:
        T_ASSERT(!TT_Word("No", 255, 0, 0)); /* a number is no text */
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 12:
        if (ed.doc.done) {
            Ed_Undo();
            break;
        }
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_previews_a_text_with_colour_codes) {
    FOR_LOOP(e, 2) {
        TE_Begin(TT_Step);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        tt_ed = e, tt_click = 0;
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 13u);
    }
    Cvar_Set("fs_expansion", "0");
}
