/*
 * test_editor_import_preview.c - the Import Manager's preview of the chosen file
 * (games/warcraft-3/editor/ed_import_preview.c, docs/editor/import-preview.md) and icons drawn again after their file
 * changes (ed_assets.c's Ed_AssetChanged). On the pathing map of each edition an image and a sound are dropped: with
 * nothing chosen the strip says so; the image chosen is drawn by its path in the archive with its size in pixels; the
 * sound chosen shows the Sound Editor's format line of the edition and its length, and its Play plays it from the
 * map. A file imported over the path of the Footman's icon, which the Unit palette drew, is the picture the palette
 * draws next.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_dropfile.h"
#include "games/warcraft-3/editor/ed_filecmd.h"
#include "games/warcraft-3/editor/ed_import.h"
#include "games/warcraft-3/editor/ed_sound.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TV_PIC "war3mapImported\\TvPic.blp"
#define TV_HORN "war3mapImported\\TvHorn.wav"
#define TV_RATE 8000u  // Hz; the WAV's rate, which the fixture's format line words as 8 kHz
#define TV_DATA 4000u  // bytes; half a second of 8-bit mono at TV_RATE: the length line's 0.500
#define TV_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the pathing fixture's Footman */

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, format;
} const tv_editions[] = {
    { "0", 'R', TE_PATHING, "WAV-R: 8.00 kHz, 8 Bit, 1 Kanal-R" },
    { "1", 'X', TE_PATHING_TFT, "WAV-X: 8.0 kHz, 8 Bit, 1 Kanal-X" },
};

extern PATHSTR test_sound_played; /* test_editor_sound.c's stand-in mixer */
static uint32_t tv_ed;
static PATHSTR tv_disk[2]; /* the image and the sound dropped from disk */
static char tv_icon[MAX_PATHLEN];

/* A file of n bytes on disk: a WAV's header and silence, or bytes only the import holds. */
static void TV_Write(cstring_t path, bool wav) {
    uint8_t head[44] = "RIFF....WAVEfmt ";
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    uint32_t const v[] = { 16, 1 | (1u << 16), TV_RATE, TV_RATE, 1 | (8u << 16) }; /* PCM, mono, 8 bit */
    memcpy(head + 16, v, sizeof(v)), memcpy(head + 36, "data", 4), memcpy(head + 40, &(uint32_t){ TV_DATA }, 4);
    memcpy(head + 4, &(uint32_t){ 36 + TV_DATA }, 4);
    if (wav) {
        fwrite(head, 1, sizeof(head), f);
        FOR_LOOP(i, TV_DATA) fputc(128, f);
    } else fputs("not a texture, only the bytes the import holds", f);
    fclose(f);
}

static edUnitObj_t const *TV_Footman(void) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == TV_HXFT) return o;
    return NULL;
}

static void TV_Step(void) {
    char line[2 * ED_MOD_TEXT];
    float x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_DropFiles((cstring_t[]){ tv_disk[0], tv_disk[1] }, 2);
        Ed_ImportOpen(), te.wait = 1, te.stage++;
        break;
    case 1:
        /* the window comes up a frame after the drop with the last file it imported chosen: the sound */
        if (!TE_Find("TvHorn.wav")) break;
        snprintf(line, sizeof(line), "%s %s", edsn.text[SK_P_FORMAT], tv_editions[tv_ed].format);
        T_ASSERT(TE_Find(line));
        snprintf(line, sizeof(line), "%s 0.500", edsn.text[SK_P_LENGTH]);
        T_ASSERT(TE_Find(line));
        test_sound_played[0] = '\0';
        if (TE_ClickModule(edsn.text[SK_PLAY])) te.wait = 1, te.stage++;
        break;
    case 2:
        T_STREQ(test_sound_played, TV_HORN);
        if (TE_ClickModule("TvPic.blp")) te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(TE_Icon(TV_PIC, &x, &y)); /* by its path in the archive: the overlay hands the renderer the import */
        T_ASSERT(TE_Find("32 x 32 pixels"));
        Ed_Undo(), te.wait = 1, te.stage++; /* the drop undone: nothing left to choose */
        break;
    case 4:
        T_ASSERT(TE_Find("Choose a file to preview it here."));
        TE_Key(SDLK_u, 0), te.wait = 1, te.stage++; /* the Unit palette */
        break;
    case 5: {
        edUnitObj_t const *o = TV_Footman();
        T_NOT_NULL(o);
        if (!o) return (void)(te.stage = 7);
        snprintf(tv_icon, sizeof(tv_icon), "%s", o->b.icon);
        T_ASSERT(TE_Icon(tv_icon, &x, &y));
        uint8_t const bytes[] = "a new picture under the data's path";
        T_ASSERT(Ed_FilesBegin((cstring_t[]){ "war3map.imp", tv_icon }, 2));
        T_EQ(W3_ImportAdd(&ed.doc.map, tv_icon, true, bytes, sizeof(bytes)), W3_IMP_OK);
        Ed_FilesEnd(S_MENU_IMPORTMANAGER);
        te.wait = 1, te.stage++;
        break;
    }
    case 6:
        /* the old picture lost its name: a button still drawing it would find no texture of the name drawn */
        T_ASSERT(TE_Icon(tv_icon, &x, &y));
        te.stage++;
        break;
    case 7: TE_Close(), te.stage++; break;
    case 8: {
        char no[ED_MAX_STRING];
        if (TE_Click(TE_Tagged("Nein-#", tv_editions[tv_ed].tag, no, sizeof(no)))) te.stage++;
        break;
    }
    }
}

TEST(editor_import_preview, shows_an_image_a_sound_and_icons_imported_over) {
    snprintf(tv_disk[0], sizeof(tv_disk[0]), "%s", Test_TempPath("TvPic.blp"));
    snprintf(tv_disk[1], sizeof(tv_disk[1]), "%s", Test_TempPath("TvHorn.wav"));
    TV_Write(tv_disk[0], false), TV_Write(tv_disk[1], true);
    FOR_LOOP(e, sizeof(tv_editions) / sizeof(*tv_editions)) {
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        tv_ed = e;
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
    remove(tv_disk[0]), remove(tv_disk[1]);
}
