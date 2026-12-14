/*
 * test_editor_disbtn.c - the disabled icon offered for an imported command button icon
 * (games/warcraft-3/editor/ed_import_dis.c, docs/editor/disabled-icons.md). Retail's look on a known image: black at
 * the bevel, the measured ramp, 0.49 of the brightness with 60 percent of the colour kept, at 32 pixels as at 64. On
 * the generated launch map of each edition a dropped folder with a BTN icon and another picture raises one toast;
 * its button puts the DISBTN at war3skins.txt's CommandButtonDisabledArtPath (the fixture's own per edition) as one edit Undo takes back, and an
 * icon whose DISBTN the map holds raises none.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_dropfile.h"
#include "games/warcraft-3/editor/ed_import.h"
#include "games/warcraft-3/editor/ed_import_dis.h"
#include "editor/edp.h"

#define TB_SIDE 64 // pixels; a retail icon's side
/* Where the disabled icon goes in each edition: the fixture war3skins.txt's CommandButtonDisabledArtPath, not retail's. */
static cstring_t const tb_dirs[] = { "ReplaceableTextures\\TestDisabled-R\\", "ReplaceableTextures\\TestDisabled-X\\" };

static cstring_t const tb_maps[] = { "Maps\\Launch-generated.w3m", "Maps\\Launch-generated.w3x" };
static cstring_t const tb_expansions[] = { "0", "1" };
static PATHSTR tb_pack;
static uint32_t tb_ed;
static char tb_dis[W3_IMPORT_PATH], tb_done[ED_MAX_STRING];

/* A side x side image of one colour, opaque. */
static w3Image_t *TB_Image(uint32_t side, uint8_t r, uint8_t g, uint8_t b) {
    w3Image_t *img = malloc(sizeof(*img) + side * side * 4);
    img->width = img->height = side;
    FOR_LOOP(i, side * side) img->rgba[i * 4] = r, img->rgba[i * 4 + 1] = g, img->rgba[i * 4 + 2] = b, img->rgba[i * 4 + 3] = 255;
    return img;
}

static uint8_t TB_At(w3Image_t const *img, uint32_t x, uint32_t y, uint32_t c) { return img->rgba[(y * img->width + x) * 4 + c]; }

TEST(editor_disbtn, the_disabled_look_is_retails_measured_one) {
    w3Image_t *img = TB_Image(TB_SIDE, 200, 100, 50), *half = TB_Image(TB_SIDE / 2, 200, 100, 50);
    float const luma = 0.299f * 200 + 0.587f * 100 + 0.114f * 50;
    Ed_ImportDisImage(img), Ed_ImportDisImage(half);
    /* the middle: 0.49 x (0.6 c + 0.4 luma) per channel */
    T_EQ(TB_At(img, 32, 32, 0), (uint8_t)(0.49f * (0.6f * 200 + 0.4f * luma) + 0.5f));
    T_EQ(TB_At(img, 32, 32, 2), (uint8_t)(0.49f * (0.6f * 50 + 0.4f * luma) + 0.5f));
    T_EQ(TB_At(img, 32, 32, 3), 255); /* alpha stays */
    T_EQ(TB_At(img, 0, 32, 0), 0);    /* the bevel is black */
    T_EQ(TB_At(img, 2, 40, 1), 0);
    /* 6 pixels in: (6 - 2.75) / 7.5 of the middle's brightness */
    T_EQ(TB_At(img, 6, 32, 0), (uint8_t)((6 - 2.75f) / 7.5f * 0.49f * (0.6f * 200 + 0.4f * luma) + 0.5f));
    T_EQ(TB_At(img, 32, 32, 0), TB_At(img, 11, 32, 0)); /* the ramp is done past 10.25 pixels */
    T_EQ(TB_At(half, 3, 16, 0), TB_At(img, 6, 32, 0)); /* half the size, half the pixels */
    free(img), free(half);
}

/* A BLP of one colour on disk, as an icon tool writes one. */
static void TB_WriteBLP(cstring_t path, uint8_t shade) {
    uint8_t *blp = NULL;
    uint32_t size = 0;
    w3Image_t *img = TB_Image(TB_SIDE, shade, shade, shade);
    T_ASSERT(W3_WriteBLPJpeg(img, 80, &blp, &size));
    FILE *f = fopen(path, "wb");
    T_ASSERT(f && fwrite(blp, 1, size, f) == size);
    if (f) fclose(f);
    free(img), free(blp);
}

/* The middle pixel's red of a BLP the map holds; -1 when it is missing or does not read. */
static int TB_Middle(cstring_t name) {
    char err[160];
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, name);
    w3Image_t *img = f ? W3_ReadBLP(f->bytes, ARRAY_COUNT(f->bytes), err, sizeof(err)) : NULL;
    int const v = img ? TB_At(img, 32, 32, 0) : -1;
    return free(img), v;
}

static void TB_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_DropFiles((cstring_t[]){ tb_pack }, 1);
        T_ASSERT(W3Map_Find(&ed.doc.map, "war3mapImported\\BTNKnightTest.blp") && !W3Map_Find(&ed.doc.map, tb_dis));
        te.wait = 1, te.stage++;
        break;
    case 1: /* the drop's toast and the offer, for the one BTN icon only */
        T_ASSERT(TE_Find("Icons without a disabled version, which unavailable buttons show: 1") != NULL);
        if (TE_Click("Make Disabled Icons")) te.stage++;
        break;
    case 2:
        if (!W3Map_Find(&ed.doc.map, tb_dis)) break;
        T_ASSERT(TB_Middle(tb_dis) > 80 && TB_Middle(tb_dis) < 120); /* about 0.49 x 200 */
        T_STREQ(ed.status, tb_done);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 3:
        T_ASSERT(!W3Map_Find(&ed.doc.map, tb_dis)); /* one Undo takes the made icon back, not the drop */
        T_ASSERT(W3Map_Find(&ed.doc.map, "war3mapImported\\BTNKnightTest.blp") != NULL);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 4: /* the DISBTN is there again: the icon imported once more under another name raises no offer for it */
        T_ASSERT(W3Map_Find(&ed.doc.map, tb_dis) != NULL);
        T_ASSERT(Ed_ImportAdd("ReplaceableTextures\\CommandButtons\\BTNKnightTest.blp", true, (uint8_t const *)"x", 1));
        te.wait = 1, te.stage++;
        break;
    case 5:
        T_ASSERT(!TE_Find("Make Disabled Icons"));
        TE_Close(), te.stage++;
        break;
    case 6: if (TE_Click(tb_ed ? "Nein-X" : "Nein-R")) te.stage++; break; /* quit without saving */
    }
}

TEST(editor_disbtn, an_imported_btn_icon_is_offered_its_disabled_icon) {
    FOR_LOOP(e, 2) {
        char path[2 * MAX_PATHLEN];
        tb_ed = e;
        snprintf(tb_dis, sizeof(tb_dis), "%sDISBTNKnightTest.blp", tb_dirs[e]);
        snprintf(tb_done, sizeof(tb_done), "Made 1 disabled icons in %s", tb_dirs[e]);
        TE_Begin(TB_Step);
        Cvar_Set("fs_expansion", tb_expansions[e]);
        snprintf(tb_pack, sizeof(tb_pack), "%s", Test_TempPath(e ? "icons-x" : "icons-r"));
        T_ASSERT(FS_CreateDirectoryPath(tb_pack));
        snprintf(path, sizeof(path), "%s/BTNKnightTest.blp", tb_pack), TB_WriteBLP(path, 200);
        snprintf(path, sizeof(path), "%s/KnightSkin.blp", tb_pack), TB_WriteBLP(path, 90);
        TE_Run(tb_maps[e]);
        T_EQ(te.stage, 7u);
    }
    Cvar_Set("fs_expansion", "0");
}
