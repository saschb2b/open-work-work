/*
 * test_editor_layout.c - World Editor's strings and window layout as the map editor reads them
 * (games/warcraft-3/editor/ed_we.c, docs/editor.md#m1-the-editor-shell-built), with test_editor.h's hand: each
 * edition's own archives (resources-src/EditorData), the dialogs' sizes and the buttons' places from
 * UI\WorldEditLayout.txt.
 */
#include "test_editor.h"

/* World Editor's strings and layout come from the edition's own archives: in Reign of Chaos War3Local.mpq's strings
 * and War3.mpq's layout; in The Frozen Throne War3xLocal.mpq's strings and War3x.mpq's layout, each replacing the
 * other file whole. A value naming another key is that key's, quotes and & marks go, && is an &, and a key the file
 * lacks shows as itself. */
TEST(editor, world_edit_strings_and_layout_follow_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_STREQ(Ed_Text(S_MENU_FILE), "Datei-R");
    T_STREQ(Ed_Text(S_MENU_OPEN), "Karte öffnen-R ...");
    T_STREQ(Ed_Text(S_MENU_PATHING), "Wege & Pfade-R");
    T_STREQ(Ed_Text(S_MENU_REGIONS), "WESTRING_MENU_REGIONS");
    T_STREQ(Ed_Text(S_TOOLBAR_UNDO), "Rückgängig-R:");
    T_STREQ(Ed_Text(S_HOTKEY_CTRL), "STRG-R+");
    T_STREQ(Ed_Text(S_UNDO_DELETE_UNIT), "Einheiten löschen-R");
    T_ASSERT(ed.lay[LAY_STRING].dlg[0] == 341 && ed.lay[LAY_STRING].dlg[1] == 61); /* not [StringDialogMac]'s */
    T_ASSERT(ed.lay[LAY_STRING].edit_pos[1] == 7 && ed.lay[LAY_STRING].edit_size[0] == 329);
    T_ASSERT(ed.lay[LAY_STRING].msg_inc == 19 && ed.lay[LAY_STRING].msg_size[1] == 17);
    T_ASSERT(ed.lay[LAY_BUTTONS].okc[0] == 71 && ed.lay[LAY_BUTTONS].left[0] == 157 && ed.lay[LAY_BUTTONS].right[1] == 25);
    T_EQ(ed.lay[LAY_LABEL].height, 17);
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(NULL));
    T_STREQ(Ed_Text(S_APPNAME), "Welt-Editor TFT-Test");
    T_STREQ(Ed_Text(S_MENU_FILE), "Datei-X");
    T_STREQ(Ed_Text(S_MENU_REGIONS), "Gebiete-X");
    T_STREQ(Ed_Text(S_MENU_EXIT), "Verlassen-X"); /* not War3x.mpq's base file */
    T_ASSERT(ed.lay[LAY_STRING].dlg[0] == 353 && ed.lay[LAY_STRING].msg_inc == 21);
    T_ASSERT(ed.lay[LAY_BUTTONS].okc[1] == 22 && ed.lay[LAY_BUTTONS].right[0] == 83);
    T_EQ(ed.lay[LAY_LABEL].height, 15);
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* What each edition's fixture layout puts where: [StringDialog]'s Dlg_Size, [OKCancelButtons]' sizes and places. */
typedef struct {
    cstring_t save_as, ok, cancel, app, yes, no;
    float dlg_w, okc_w, okc_h, left_x, right_x, button_y;
} teEdition_t;

static teEdition_t const te_editions[2] = {
    { "Karte speichern unter-R", "OK-R", "Abbrechen-R", "Welt-Editor RoC-Test", "Ja-R", "Nein-R", 341, 71, 21, 157, 79, 25 },
    { "Karte speichern unter-X", "OK-X", "Abbrechen-X", "Welt-Editor TFT-Test", "Ja-X", "Nein-X", 353, 75, 22, 163, 83, 27 },
};
static uint32_t te_edition;

/* The button labelled label is OKC_Size large with its top left x, y pixels left of and above the lower right of
 * window id's client area: its label is centred on it (Nuklear puts a middle-aligned label's top half the font's
 * height above the middle). */
static void TE_ExpectButton(cstring_t id, cstring_t label, float x, float y) {
    struct nk_window const *win = nk_window_find(&te_nk, id);
    teText_t const *t = TE_Find(label);
    float const b = te_nk.style.window.border, font = te_nk.style.font->height;
    T_ASSERT(win && t);
    if (!win || !t) return;
    T_FEQ(t->rect.x + t->rect.w / 2, win->bounds.x + win->bounds.w - b - x + te_editions[te_edition].okc_w / 2, TE_SLOP);
    T_FEQ(t->rect.y + font / 2, win->bounds.y + win->bounds.h - b - y + te_editions[te_edition].okc_h / 2, TE_SLOP);
}

/* Save As is [StringDialog] as wide as Dlg_Size with OK at Left_Pos and Cancel at Right_Pos; the save-changes question
 * puts Yes as far left of No as OK is of Cancel. */
static void TE_StepLayout(void) {
    teEdition_t const *e = &te_editions[te_edition];
    float const step = e->left_x - e->right_x;
    struct nk_window const *win;
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_s, KMOD_LCTRL), te.stage++; break;
    case 1:
        if (!TE_Find(e->save_as) || !(win = nk_window_find(&te_nk, "saveas"))) break;
        T_FEQ(win->bounds.w, e->dlg_w + 2 * te_nk.style.window.border, 0.01f);
        TE_ExpectButton("saveas", e->ok, e->left_x, e->button_y);
        TE_ExpectButton("saveas", e->cancel, e->right_x, e->button_y);
        if (TE_Click(e->cancel)) te.stage++;
        break;
    case 2:
        if (ed.dialog != DLG_NONE) break;
        Ed_Delete(LAYER_DOODADS, 0);
        TE_Close(), te.stage++;
        break;
    case 3:
        if (!TE_Find(e->app)) break;
        TE_ExpectButton("ask", e->yes, e->left_x + step, e->button_y);
        TE_ExpectButton("ask", e->no, e->left_x, e->button_y);
        TE_ExpectButton("ask", e->cancel, e->right_x, e->button_y);
        if (TE_Click(e->no)) te.stage++;
        break;
    }
}

TEST(editor, dialogs_take_their_places_from_world_edit_layout) {
    te_edition = 0;
    TE_Begin(TE_StepLayout);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 4u);

    te_edition = 1;
    TE_Begin(TE_StepLayout);
    Cvar_Set("fs_expansion", "1");
    TE_Run("Maps\\Codec\\TFT.w3x");
    Cvar_Set("fs_expansion", "0");
    T_EQ(te.stage, 4u);
}
