/*
 * test_editor_dialogmove.c - dialogs dragged by their title bar (games/warcraft-3/editor/ed_dialog.c,
 * docs/editor/dialogs.md) with test_editor.h's hand, in each edition, on the pathing maps: the Open dialog and a
 * placed unit's properties dialog follow a drag of their title, their parts with them, stay where they were let go,
 * keep a strip of the title in the window however far the drag goes, and open in the middle again the next time.
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_objprops.h"

#define TM_DX 150.0f // pixels; how far the drag goes right
#define TM_DY 90.0f  // pixels; and down
#define TM_FAR 5000  // pixels; a drag past every edge of the window

static struct {
    cstring_t expansion, map;
    char tag;
} const tm_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t tm_ed;          /* the edition of the running test */
static struct nk_rect tm_from;  /* the dialog's place before the drag */
static struct nk_rect tm_ok;    /* its OK button's text before the drag */

static cstring_t TM_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tm_editions[tm_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* The dialog's window as Nuklear holds it; NULL while none is up. */
static struct nk_window const *TM_Dialog(void) {
    struct nk_window const *w = ed.dialog == DLG_NONE ? NULL : nk_window_find(ed.nk, ed.nk->active->name_string);
    return w && (w->flags & NK_WINDOW_TITLE) ? w : NULL;
}

static bool TM_Centred(struct nk_rect r) {
    return fabsf(r.x + r.w / 2 - TE_WINDOW_W / 2.0f) <= 1 && fabsf(r.y + r.h / 2 - TE_WINDOW_H / 2.0f) <= 1;
}

/* One dialog over ten stages from base, opened by open: it starts in the middle; a press on its title and a move take
 * it along (it stayed where it was), its OK button with it; let go, it stays; a drag far past the lower right and one
 * far past the upper left each leave a part of the title bar in the window; Escape closes it. */
static void TM_Drag(uint32_t base, void (*open)(void)) {
    struct nk_window const *w = TM_Dialog();
    teText_t const *ok = TE_Find(TM_T("OK-#"));
    switch (te.stage - base) {
    case 0: if (ed.doc.open && ed.dialog == DLG_NONE) open(), te.wait = 2, te.stage++; break;
    case 1:
        if (!w || !ok) break;
        T_ASSERT(TM_Centred(w->bounds));
        tm_from = w->bounds, tm_ok = ok->rect;
        TE_Down(w->bounds.x + w->bounds.w / 2, w->bounds.y + 6), te.wait = 1, te.stage++;
        break;
    case 2: TE_Move(te.mx + TM_DX, te.my + TM_DY), te.wait = 1, te.stage++; break;
    case 3:
        if (!w || !ok) break;
        T_ASSERT(w->bounds.x == tm_from.x + TM_DX && w->bounds.y == tm_from.y + TM_DY);
        T_ASSERT(w->bounds.w == tm_from.w && w->bounds.h == tm_from.h);
        T_ASSERT(ok->rect.x == tm_ok.x + TM_DX && ok->rect.y == tm_ok.y + TM_DY);
        TE_Up(), te.stage++;
        break;
    case 4:
        if (!w) break;
        T_ASSERT(w->bounds.x == tm_from.x + TM_DX && w->bounds.y == tm_from.y + TM_DY); /* it stays */
        TE_Down(w->bounds.x + w->bounds.w / 2, w->bounds.y + 6), te.wait = 1, te.stage++;
        break;
    case 5: TE_Move(te.mx + TM_FAR, te.my + TM_FAR), te.wait = 1, te.stage++; break;
    case 6:
        if (!w) break;
        T_ASSERT(w->bounds.x < TE_WINDOW_W && w->bounds.x > TE_WINDOW_W / 2);
        T_ASSERT(w->bounds.y < TE_WINDOW_H && w->bounds.y > TE_WINDOW_H / 2);
        TE_Move(te.mx - 2 * TM_FAR, te.my - 2 * TM_FAR), te.wait = 1, te.stage++;
        break;
    case 7:
        if (!w) break;
        T_ASSERT(w->bounds.x + w->bounds.w > 0 && w->bounds.x < 0); /* a strip of the title is left to grab */
        T_ASSERT(w->bounds.y >= 0 && w->bounds.y < TE_WINDOW_H / 2); /* and the whole bar's height */
        TE_Up(), te.stage++;
        break;
    case 8: TE_Key(SDLK_ESCAPE, 0), te.stage++; break;
    case 9: if (ed.dialog == DLG_NONE) te.stage++; break;
    }
}

static void TM_OpenMap(void) { TE_Key(SDLK_o, KMOD_LCTRL); }
static void TM_OpenUnit(void) { ed.sel = (edPick_t){ LAYER_UNITS, 0 }, Ed_CmdObjectProps(); }

/* The Open dialog dragged, then a unit's properties, then Open again: it is back in the middle. */
static void TM_Step(void) {
    struct nk_window const *w = ed.doc.open ? TM_Dialog() : NULL;
    if (te.stage < 10) TM_Drag(0, TM_OpenMap);
    else if (te.stage < 20) TM_Drag(10, TM_OpenUnit);
    else if (te.stage == 20) TM_OpenMap(), te.stage++;
    else if (te.stage == 21 && w && TE_Find(TM_T("OK-#"))) {
        T_ASSERT(TM_Centred(w->bounds));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
    } else if (te.stage == 22 && ed.dialog == DLG_NONE) {
        T_ASSERT(!ed.doc.count && !Ed_Dirty());
        TE_Close(), te.stage++;
    }
}

TEST(editor, dialogs_move_by_their_title_bar_and_stay_in_the_window) {
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tm_ed = e;
        TE_Begin(TM_Step);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        TE_Run(tm_editions[e].map);
        T_EQ(te.stage, 23u);
    }
    Cvar_Set("fs_expansion", "0");
}
