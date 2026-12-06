/*
 * test_editor_overwrite.c - Save As onto a file that exists (games/warcraft-3/editor/ed_overwrite.c,
 * docs/editor/escape.md) with test_editor.h's hand, on the Codec maps of each edition: the question is World Editor's
 * WESTRING_WARNING_OVERWRITEFILE with the path in it, No and Escape leave the file byte for byte and are back in Save
 * As, Yes replaces it. The fixture strings differ per edition and from retail's, with the %s elsewhere in the line.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

/* An edition: its fs_expansion, the Codec map, where Save As puts it, and the question's two lines and buttons. */
static struct {
    cstring_t expansion, map, saved, folder, name;
    cstring_t line, ask, title, yes, no, ok, save_as;
} const tw_editions[] = {
    { "0", "Maps\\Codec\\RoC.w3m", "Maps\\Over\\Map.w3m", "Maps\\Over\\", "Map.w3m",
      "Die Datei 'Maps\\Over\\Map.w3m' gibt es schon-R.", "Ersetzen-R?", "Welt-Editor RoC-Test", "Ja-R", "Nein-R",
      "OK-R", "Karte speichern unter-R" },
    { "1", "Maps\\Codec\\TFT.w3x", "Maps\\Over\\Map.w3x", "Maps\\Over\\", "Map.w3x",
      "Datei-X 'Maps\\Over\\Map.w3x' gibt es schon.", "Ersetzen-X?", "Welt-Editor TFT-Test", "Ja-X", "Nein-X",
      "OK-X", "Karte speichern unter-X" },
};

static char const tw_there[] = "the file that was there before Save As"; /* no map: a save changes every byte */
static uint32_t tw_ed;

/* Whether the file at the edition's Save As path still is tw_there. */
static bool TW_Kept(void) {
    uint32_t size = 0;
    uint8_t *got = TE_ReadSaved(tw_editions[tw_ed].saved, &size);
    bool const kept = got && size == sizeof(tw_there) - 1 && !memcmp(got, tw_there, size);
    free(got);
    return kept;
}

static void TW_WriteThere(void) {
    PATHSTR disk;
    T_ASSERT(FS_UserMapDiskPath(tw_editions[tw_ed].saved, disk, sizeof(disk)));
    FILE *f = fopen(disk, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    T_EQ(fwrite(tw_there, 1, sizeof(tw_there) - 1, f), sizeof(tw_there) - 1);
    fclose(f);
}

/* Whether the question is up as its data words it, with the file as it was. */
static bool TW_Asked(void) {
    if (ed.dialog != DLG_OVERWRITE || !TE_Find(tw_editions[tw_ed].line)) return false;
    T_ASSERT(TE_Find(tw_editions[tw_ed].ask) && TE_Find(tw_editions[tw_ed].title));
    T_ASSERT(TE_Find(tw_editions[tw_ed].yes) && TE_Find(tw_editions[tw_ed].no));
    T_ASSERT(!TE_Find(tw_editions[tw_ed].ok)); /* Save As is not drawn under it */
    T_ASSERT(TW_Kept());
    return true;
}

/* Whether Save As is up again with the name as typed, the file and the document as they were. */
static bool TW_Back(void) {
    if (ed.dialog != DLG_SAVE_AS || !TE_Find(tw_editions[tw_ed].save_as)) return false;
    T_STREQ(ed.name, tw_editions[tw_ed].saved);
    T_STREQ(ed.doc.path, tw_editions[tw_ed].map);
    T_ASSERT(TW_Kept());
    return true;
}

/* Ctrl+S on a map inside an archive asks for a name; the name of a file that exists, Enter: the question. No is back
 * in Save As; its OK asks again and Escape answers as No; Enter asks a third time and Yes saves. */
static void TW_Step(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_s, KMOD_LCTRL), te.stage++; break;
    case 1: if (TE_Find(tw_editions[tw_ed].save_as)) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 2: TE_Type(tw_editions[tw_ed].folder), te.stage++; break;
    case 3: TE_Type(tw_editions[tw_ed].name), te.stage++; break;
    case 4: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 5: if (TW_Asked() && TE_Click(tw_editions[tw_ed].no)) te.stage++; break;
    case 6: if (TW_Back() && TE_Click(tw_editions[tw_ed].ok)) te.stage++; break;
    case 7: if (TW_Asked()) TE_Key(SDLK_ESCAPE, 0), te.stage++; break;
    case 8: if (TW_Back()) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 9: if (TW_Asked() && TE_Click(tw_editions[tw_ed].yes)) te.stage++; break;
    case 10:
        if (ed.dialog != DLG_NONE) break;
        T_STREQ(ed.doc.path, tw_editions[tw_ed].saved);
        T_ASSERT(!TW_Kept());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, save_as_asks_before_it_replaces_a_file) {
    FOR_LOOP(e, sizeof(tw_editions) / sizeof(*tw_editions)) {
        tw_ed = e;
        TE_Begin(TW_Step);
        Cvar_Set("fs_expansion", tw_editions[e].expansion);
        TW_WriteThere();
        TE_Run(tw_editions[e].map);
        T_EQ(te.stage, 11u);
        T_ASSERT(TE_SameAs(tw_editions[e].saved, tw_editions[e].map));
        TE_RemoveSaved(tw_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}
