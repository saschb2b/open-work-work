/*
 * test_editor_fit.c - texts that were cut (games/warcraft-3/editor/ed_fit.c, docs/editor/fit.md) with test_editor.h's
 * hand, in each edition, on the pathing maps: the tooltip of the palette button nearest the window's right edge
 * lies inside the window, and Map Properties draws each of its five tabs' texts whole, one beside the other, inside
 * the dialog.
 */
#include <string.h>

#include "test_editor.h"

#define TF_TABS 5 // Map Properties' pages

static struct {
    cstring_t expansion, map, scenario, props, cancel, tabs[TF_TABS];
} const tf_editions[] = {
    { "0", TE_PATHING, "Szenario-R", "Kartenbeschreibung-R ...", "Abbrechen-R", { "Beschreibung-R", "Optionen-R", "Größe und Kameragrenzen-R", "Lade-Bildschirm-R", "Prolog-Bildschirm-R" } }, /* in the pages' order */
    { "1", TE_PATHING_TFT, "Szenario-X", "Kartenbeschreibung-X ...", "Abbrechen-X", { "Beschreibung-X", "Optionen-X", "Größe und Kameragrenzen-X", "Lade-Bildschirm-X", "Prolog-Bildschirm-X" } },
};

static uint32_t tf_ed;    /* the edition of the running test */
static uint32_t tf_texts; /* texts a frame draws before the pointer rests on the button */

/* The middle of the image drawn furthest right: the terrain palette's last button of a row. */
static struct nk_vec2 TF_RightmostImage(void) {
    struct nk_rect r = { 0 };
    FOR_LOOP(i, te.num_images) if (te.images[i].rect.x + te.images[i].rect.w > r.x + r.w) r = te.images[i].rect;
    return nk_vec2(r.x + r.w / 2, r.y + r.h / 2);
}

/* The first text of the frame that is text: a tab is drawn before its page, whose label may say the same. */
static teText_t const *TF_First(cstring_t text) {
    FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, text)) return &te.texts[i];
    return NULL;
}

static void TF_Step(void) {
    switch (te.stage) {
    case 0: {
        if (!ed.doc.open || !te.num_images) break;
        struct nk_vec2 const at = TF_RightmostImage();
        tf_texts = te.num_texts;
        T_ASSERT(at.x > TE_WINDOW_W - 64); /* near enough to the edge for its tooltip to reach past it */
        TE_Move(at.x, at.y), te.wait = 2, te.stage++;
        break;
    }
    case 1: {
        teText_t const *tip = &te.texts[te.num_texts - 1]; /* a tooltip is drawn over everything, last */
        T_EQ(te.num_texts, tf_texts + 1);
        T_ASSERT(tip->rect.x >= 0 && tip->rect.x + tip->rect.w <= TE_WINDOW_W);
        TE_Move(TE_WINDOW_W / 2, TE_WINDOW_H / 2), te.stage++;
        break;
    }
    case 2: if (TE_Click(tf_editions[tf_ed].scenario)) te.stage++; break;
    case 3: if (TE_Click(tf_editions[tf_ed].props)) te.stage++; break;
    case 4: {
        teText_t const *cancel = TE_Find(tf_editions[tf_ed].cancel), *last = NULL;
        if (ed.dialog != DLG_MAPPROPS || !cancel) break;
        FOR_LOOP(i, TF_TABS) {
            teText_t const *t = TF_First(tf_editions[tf_ed].tabs[i]); /* whole: a cut text is another text */
            T_NOT_NULL(t);
            if (!t) continue;
            T_ASSERT(!last || (t->rect.x >= last->rect.x + last->rect.w && t->rect.y == last->rect.y));
            last = t;
        }
        /* the last tab ends inside the dialog, whose right edge lies past its Cancel button */
        T_ASSERT(last && last->rect.x + last->rect.w <= cancel->rect.x + cancel->rect.w + (float)ed.lay[LAY_LABEL].height);
        if (TE_Click(tf_editions[tf_ed].cancel)) te.stage++;
        break;
    }
    case 5: if (ed.dialog == DLG_NONE) TE_Close(), te.stage++; break;
    }
}

TEST(editor, tooltips_and_tabs_show_their_whole_text) {
    FOR_LOOP(e, sizeof(tf_editions) / sizeof(*tf_editions)) {
        tf_ed = e;
        TE_Begin(TF_Step);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}
