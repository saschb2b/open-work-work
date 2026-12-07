/*
 * test_editor_folder.c - Open and Save As remember their last folder (games/warcraft-3/editor/ed_folder.c,
 * docs/editor/last-folder.md) with test_editor.h's hand, in each edition: Open's field starts empty, then in the
 * folder the last map was opened from, and typing goes on after it; Save As suggests a map from an archive below Maps,
 * then in the folder the last one was saved to; both are cvars the user's config keeps, set even by the save that
 * answers Exit's question.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

#define TF_FOLDER "Maps\\My Own Maps\\Deep" /* spaces: the console command that sets the cvar quotes it */
#define TF_LATER "Maps\\Later"

/* An edition: its fs_expansion, the map opened first and its name, the one opened second and its name, and the titles
 * of Open, Save As and the save-changes question's Yes. */
static struct {
    cstring_t expansion, first, first_name, second, second_name, open, save_as, yes;
} const tf_editions[] = {
    { "0", "Maps\\Codec\\RoC.w3m", "RoC.w3m", "Maps\\Editor\\Pathing.w3m", "Pathing.w3m", "Karte öffnen-R",
      "Karte speichern unter-R", "Ja-R" },
    { "1", "Maps\\Codec\\TFT.w3x", "TFT.w3x", "Maps\\Editor\\Pathing.w3x", "Pathing.w3x", "Karte öffnen-X",
      "Karte speichern unter-X", "Ja-X" },
};

static uint32_t tf_ed;

static bool TF_Dialog(edDialog_t dialog, cstring_t title) { return ed.dialog == dialog && TE_Find(title); }

/* Open with no folder remembered: an empty field. The first map by its path; Open again starts in its folder and
 * typing goes on after it. The second map from another folder: Open then starts there. Save As of a map from an
 * archive suggests it below Maps; saved into a folder of its own, the first map opened again is suggested there. A
 * doodad deleted and Exit: Yes asks for a name, and the folder typed there is remembered though the editor closes. */
static void TF_Step(void) {
    char want[MAX_PATHLEN];
    switch (te.stage) {
    case 0: TE_Key(SDLK_o, KMOD_LCTRL), te.stage++; break;
    case 1:
        if (!TF_Dialog(DLG_OPEN, tf_editions[tf_ed].open)) break;
        T_STREQ(ed.name, "");
        TE_Type("Maps\\Codec\\"), te.stage++;
        break;
    case 2: TE_Type(tf_editions[tf_ed].first_name), te.stage++; break;
    case 3: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 4: if (!strcmp(ed.doc.path, tf_editions[tf_ed].first)) TE_Key(SDLK_o, KMOD_LCTRL), te.stage++; break;
    case 5:
        if (!TF_Dialog(DLG_OPEN, tf_editions[tf_ed].open)) break;
        T_STREQ(ed.name, "Maps\\Codec\\");
        T_ASSERT(TE_Find(tf_editions[tf_ed].first) && !TE_Find(tf_editions[tf_ed].second)); /* the list is filtered */
        TE_Type("x"), te.stage++;
        break;
    case 6:
        if (!strcmp(ed.name, "Maps\\Codec\\")) break; /* the typing lands with the next frame */
        T_STREQ(ed.name, "Maps\\Codec\\x"); /* the cursor stood after the folder */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 7: TE_Type("Maps\\Editor\\"), te.stage++; break;
    case 8: TE_Type(tf_editions[tf_ed].second_name), te.stage++; break;
    case 9: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 10: if (!strcmp(ed.doc.path, tf_editions[tf_ed].second)) TE_Key(SDLK_o, KMOD_LCTRL), te.stage++; break;
    case 11:
        if (!TF_Dialog(DLG_OPEN, tf_editions[tf_ed].open)) break;
        T_STREQ(ed.name, "Maps\\Editor\\");
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 12: if (ed.dialog == DLG_NONE) TE_Key(SDLK_s, KMOD_LCTRL), te.stage++; break;
    case 13:
        if (!TF_Dialog(DLG_SAVE_AS, tf_editions[tf_ed].save_as)) break;
        snprintf(want, sizeof(want), "Maps\\%s", tf_editions[tf_ed].second_name);
        T_STREQ(ed.name, want); /* nothing remembered: below Maps, as before */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 14: TE_Type(TF_FOLDER "\\"), te.stage++; break;
    case 15: TE_Type(tf_editions[tf_ed].second_name), te.stage++; break;
    case 16: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 17: if (ed.dialog == DLG_NONE && ed.doc.disk[0]) TE_Key(SDLK_o, KMOD_LCTRL), te.stage++; break;
    case 18:
        if (!TF_Dialog(DLG_OPEN, tf_editions[tf_ed].open)) break;
        T_STREQ(ed.name, "Maps\\Editor\\"); /* a save does not move Open's folder */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 19: TE_Type(tf_editions[tf_ed].first), te.stage++; break;
    case 20: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 21: if (!strcmp(ed.doc.path, tf_editions[tf_ed].first)) TE_Key(SDLK_s, KMOD_LCTRL), te.stage++; break;
    case 22:
        if (!TF_Dialog(DLG_SAVE_AS, tf_editions[tf_ed].save_as)) break;
        snprintf(want, sizeof(want), TF_FOLDER "\\%s", tf_editions[tf_ed].first_name);
        T_STREQ(ed.name, want);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 23:
        if (ed.dialog != DLG_NONE) break;
        Ed_Delete(LAYER_DOODADS, 0);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 24: if (ed.dialog == DLG_DISCARD && TE_Click(tf_editions[tf_ed].yes)) te.stage++; break;
    case 25: if (TF_Dialog(DLG_SAVE_AS, tf_editions[tf_ed].save_as)) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 26: TE_Type(TF_LATER "\\"), te.stage++; break;
    case 27: TE_Type(tf_editions[tf_ed].first_name), te.stage++; break;
    case 28: TE_Key(SDLK_RETURN, 0), te.stage++; break; /* saves, and the editor closes */
    }
}

TEST(editor, open_and_save_as_remember_their_last_folder) {
    FOR_LOOP(e, sizeof(tf_editions) / sizeof(*tf_editions)) {
        char saved[MAX_PATHLEN], later[MAX_PATHLEN];
        snprintf(saved, sizeof(saved), TF_FOLDER "\\%s", tf_editions[e].second_name);
        snprintf(later, sizeof(later), TF_LATER "\\%s", tf_editions[e].first_name);
        tf_ed = e;
        TE_Begin(TF_Step);
        T_STREQ(Cvar_String("ed_open_folder", ""), ""); /* a test begins with nothing remembered */
        T_STREQ(Cvar_String("ed_save_folder", ""), "");
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        TE_RemoveSaved(saved), TE_RemoveSaved(later);
        TE_Run(NULL);
        T_EQ(te.stage, 29u);
        T_STREQ(Cvar_String("ed_open_folder", ""), "Maps\\Codec");
        T_STREQ(Cvar_String("ed_save_folder", ""), TF_LATER);
        T_ASSERT(Cvar_Get("ed_open_folder", "", 0)->flags & CVAR_ARCHIVE); /* the user's config keeps them */
        T_ASSERT(Cvar_Get("ed_save_folder", "", 0)->flags & CVAR_ARCHIVE);
        TE_RemoveSaved(saved), TE_RemoveSaved(later);
    }
    Cvar_Set("fs_expansion", "0");
}
