/*
 * test_editor_objvalue.c - the Object Editor's value dialog for a number (games/warcraft-3/editor/ed_object_ui.c,
 * ed_object.c, docs/editor/object-value.md) with test_editor.h's hand, in each edition, on the pathing maps' Footman
 * hXft: Hit Points, which the fixture's Units\UnitMetaData.slk limits to 1 to 90000 (The Frozen Throne 80000, numbers
 * no retail file has). The dialog opens with the old value selected, so typing replaces it; it shows the field's
 * limits; a number past a limit is put to the limit in the field and the dialog stays, so the correction is seen
 * before OK takes it.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TV_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the fixture's Footman */
#define TV_UHPM MAKEFOURCC('u', 'h', 'p', 'm') /* Hit Points */

/* The edition a test runs in: its fs_expansion, the letter its strings end in, its map, and Hit Points' limits as
 * the dialog shows them and its upper one alone. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, limits, max;
} const tv_editions[] = {
    { "0", 'R', TE_PATHING, "(1 to 90000)", "90000" },
    { "1", 'X', TE_PATHING_TFT, "(1 to 80000)", "80000" },
};

static cstring_t const tv_walk[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                     "Einheiten-#", "Fußvolk-#", NULL };
static uint32_t tv_ed, tv_click; /* the edition of the running test; the next click of its walk */

static cstring_t TV_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tv_editions[tv_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* Return pressed and let go: Nuklear counts a key as pressed again only after it went up. */
static void TV_Return(void) {
    TE_Key(SDLK_RETURN, 0);
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYUP, .state = SDL_RELEASED, .keysym = { .sym = SDLK_RETURN } } });
}

/* The value the field list draws after Hit Points' label. */
static bool TV_Shows(cstring_t value) {
    teText_t const *t = TE_Find(TV_T("Werte-# - Trefferpunkte-#"));
    return t && t + 1 < te.texts + te.num_texts && !strcmp(t[1].text, value);
}

/* Hit Points opened with Return: the limits are drawn beside "Enter Number", and a 7 typed at once replaces the old
 * value (it went in before it: 7425). 999999 more makes 7999999, past the upper limit: Return puts the limit into the
 * field and the dialog stays, with no edit made (it closed, the value cut without a sign). The limit is selected
 * again, so a 5 replaces it, and Return takes 5: one edit. */
static void TV_Step(void) {
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, "war3map.w3u");
    objFile_t const *w3u = file ? file->data : NULL;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !tv_walk[tv_click]) te.stage += ed.doc.open;
        else if (TE_Click(TV_T(tv_walk[tv_click]))) tv_click++;
        break;
    case 1: if (TE_Click(TV_T("Werte-# - Trefferpunkte-#"))) te.stage++; break;
    case 2: if (edoe.field >= 0) TV_Return(), te.stage++; break;
    case 3:
        if (ed.dialog != DLG_OBJECT || !TE_Find(TV_T("Zahl eingeben:-#"))) break;
        T_ASSERT(TE_Find(tv_editions[tv_ed].limits));
        te.wait = 2, te.stage++;
        break;
    case 4: TE_Type("7"), te.stage++; break;
    case 5:
        T_STREQ(edoe.value, "7");
        TE_Type("999999"), te.stage++;
        break;
    case 6:
        T_STREQ(edoe.value, "7999999");
        TV_Return(), te.stage++;
        break;
    case 7: {
        teText_t const *msg = TE_Find(TV_T("Zahl eingeben:-#")), *num = TE_Find(tv_editions[tv_ed].max);
        T_EQ(ed.dialog, DLG_OBJECT);
        T_STREQ(edoe.value, tv_editions[tv_ed].max);
        T_ASSERT(!ed.doc.count && msg && num);
        /* the field is below its message, [StringDialog]'s MsgIncrement down (it lay on the message and hid it) */
        T_ASSERT(msg && num && num->rect.y >= msg->rect.y + msg->rect.h);
        te.wait = 2, te.stage++;
        break;
    }
    case 8: TE_Type("5"), te.stage++; break;
    case 9:
        T_STREQ(edoe.value, "5");
        TV_Return(), te.stage++;
        break;
    case 10: {
        if (ed.dialog != DLG_NONE) break;
        objMod_t const *m = w3u ? W3_ObjMod(W3_ObjRecord(w3u, TV_HXFT), TV_UHPM, 0) : NULL;
        T_ASSERT(ed.doc.count == 1 && m && m->value.i == 5 && TV_Shows("5"));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 11: if (!Ed_Dirty()) TE_Close(), te.stage++; break;
    }
}

TEST(editor, the_value_dialog_selects_the_old_number_and_shows_a_limit_before_ok) {
    FOR_LOOP(e, sizeof(tv_editions) / sizeof(*tv_editions)) {
        tv_ed = e, tv_click = 0;
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 12u);
    }
    Cvar_Set("fs_expansion", "0");
}
