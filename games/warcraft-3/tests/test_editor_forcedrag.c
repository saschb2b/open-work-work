/*
 * test_editor_forcedrag.c - the Scenario dialog's Forces page by dragging (docs/editor/force-drag.md), with
 * test_editor.h's hand, in each edition, on the pathing maps: a player row pressed, the pointer moved and the button
 * released over a force's row moves the player into that force, and released over another player's row into that
 * player's force. test_editor_scen.c has the two clicks, which stay.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_scen.h"

#define TF_INDENT "    " /* what a player's row begins with in the tree (ed_scen.c's ED_SC_INDENT) */

static struct {
    cstring_t expansion, map, scenario, players, name, none, computer, forces, custom, add, added, player, cancel;
} const tf_editions[] = {
    { "0", TE_PATHING, "Szenario-R", "Spieler-Eigenschaften-R ...", "Spieler-Name-R", "Nichts-R", "Computer-R", "Streitmächte-R", "Eigene Streitmächte verwenden-R", "Streitmacht hinzufügen-R", "Streitmacht-R 3", TF_INDENT "Spieler-R 2", "Abbrechen-R" },
    { "1", TE_PATHING_TFT, "Szenario-X", "Spieler-Eigenschaften-X ...", "Spieler-Name-X", "Nichts-X", "Computer-X", "Streitmächte-X", "Eigene Streitmächte verwenden-X", "Streitmacht hinzufügen-X", "Streitmacht-X 3", TF_INDENT "Spieler-X 2", "Abbrechen-X" },
};

static uint32_t tf_ed; /* the edition of the running test */

/* The first text of the frame that is text (a list's row, before a popup's), or that label starts with when cut is
 * set: the editor's font is wider than World Editor's, so a tab or a button shows only the start of its text. */
static teText_t const *TF_Text(cstring_t label, bool cut) {
    FOR_LOOP(i, te.num_texts) {
        size_t const n = strlen(te.texts[i].text);
        if (cut ? n >= 3 && !strncmp(label, te.texts[i].text, n) : !strcmp(te.texts[i].text, label)) return &te.texts[i];
    }
    return NULL;
}

static bool TF_Click(cstring_t label, bool cut) {
    teText_t const *t = TF_Text(label, cut);
    return t && (TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, true);
}

/* A drag's two ends: the button down on one row, the pointer over another. */
static bool TF_Press(cstring_t row) {
    teText_t const *t = TF_Text(row, false);
    return t && (TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), true);
}

static bool TF_Over(cstring_t row) {
    teText_t const *t = TF_Text(row, false);
    return t && (TE_Move(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), true);
}

/* The first player row of the tree that is not the dragged player's: a player of the first force. */
static cstring_t TF_OtherRow(void) {
    FOR_LOOP(i, te.num_texts)
        if (!strncmp(te.texts[i].text, TF_INDENT, strlen(TF_INDENT)) && strcmp(te.texts[i].text, tf_editions[tf_ed].player))
            return te.texts[i].text;
    return NULL;
}

/* Player 2 is added (the first empty slot made a computer's; it joins the force that held its bit, the second), custom
 * forces are turned on and a third force added. The player's row dragged onto the third force's row moves it there;
 * dragged onto a row of a player of the first force, into the first force. A press and a release on the row itself
 * moves nothing and leaves the player chosen, for the click on a force that follows. */
static void TF_Step(void) {
    w3iFile_t const *w = ed_sc.work.w3i;
    uint32_t const bit = 1u << 1;
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(tf_editions[tf_ed].scenario)) te.stage++; break;
    case 1: if (TE_Click(tf_editions[tf_ed].players)) te.stage++; break;
    case 2: if (TE_Find(tf_editions[tf_ed].name) && TF_Click(tf_editions[tf_ed].none, false)) te.stage++; break;
    case 3: if (TE_Click(tf_editions[tf_ed].computer)) te.stage++; break;
    case 4: if (w && ARRAY_COUNT(w->playerList) == 4 && TF_Click(tf_editions[tf_ed].forces, true)) te.stage++; break;
    case 5: if (TF_Text(tf_editions[tf_ed].add, true) && TE_Click(tf_editions[tf_ed].custom)) te.stage++; break;
    case 6: if (w->flags & use_custom_forces && TF_Click(tf_editions[tf_ed].add, true)) te.stage++; break;
    case 7:
        if (ARRAY_COUNT(w->forces) != 3 || !TE_Find(tf_editions[tf_ed].added)) break;
        T_ASSERT(w->forces[1].players & bit);
        if (TF_Press(tf_editions[tf_ed].player)) te.stage++;
        break;
    case 8: if (TF_Over(tf_editions[tf_ed].added)) te.stage++; break;
    case 9: TE_Up(), te.stage++; break;
    case 10:
        T_ASSERT(w->forces[2].players & bit && !(w->forces[1].players & bit) && !(w->forces[0].players & bit));
        T_EQ(ed_sc.moving, -1);
        if (TF_Press(tf_editions[tf_ed].player)) te.stage++;
        break;
    case 11: if (TF_OtherRow() && TF_Over(TF_OtherRow())) te.stage++; break;
    case 12: TE_Up(), te.stage++; break;
    case 13:
        T_ASSERT(w->forces[0].players & bit && !(w->forces[2].players & bit));
        T_EQ(ed_sc.moving, -1);
        if (TF_Press(tf_editions[tf_ed].player)) te.stage++;
        break;
    case 14: TE_Up(), te.stage++; break;
    case 15:
        T_ASSERT(w->forces[0].players & bit);
        T_EQ(ed_sc.moving, 1); /* chosen, as a click chooses it */
        if (TE_Click(tf_editions[tf_ed].cancel)) te.stage++;
        break;
    case 16: if (ed.dialog == DLG_NONE) TE_Close(), te.stage++; break;
    }
}

TEST(editor, a_player_dragged_onto_a_force_joins_it) {
    FOR_LOOP(e, sizeof(tf_editions) / sizeof(*tf_editions)) {
        tf_ed = e;
        TE_Begin(TF_Step);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, 17u);
    }
    Cvar_Set("fs_expansion", "0");
}
