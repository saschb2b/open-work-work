/*
 * test_editor_minimap.c - the minimap a changed map is saved with (games/warcraft-3/editor/ed_minimap.c,
 * games/warcraft-3/common/w3_minimap.c and w3_blp.c, docs/editor/minimap.md), with test_editor.h's hand, on the pathing
 * maps Maps\Editor\Pathing.w3m and .w3x (tools/wc3fixturegen.py pathing, pathing-tft). Their war3map.w3i margins 2, 2,
 * 1 and 3 leave vertices 2-6 by 1-5 playable, 4 tiles square, so a tile is 64 pixels of the minimap; the whole map is 8
 * tiles, 32 pixels each. Lgrs lies on x 1-4 of rows 1 and 2, Ldrt elsewhere; (2, 6) is a layer up on cliff type CLdi;
 * x and y 5-8 are under water, 60 deep by Reign of Chaos's LSha and 28 by The Frozen Throne's; XTst, whose 4 by 4
 * pathing texture is one tile, stands at 0, -64. Its units, in order: Hpal, hfoo, nfod, nmrl, ngol and a start location
 * of player 1. The fixture tables (resources-src/EditorData, minimap_textures) differ from retail and per edition:
 *   - [MinimapGeneration] turns the median, the noise and the blur off, so a test reads the colours themselves;
 *   - the ground textures' base cells are 150, 110, 60 (Lords_Dirt) and 40, 170, 50 (Lords_Grass; The Frozen
 *     Throne's Terrain.slk names Lords_Grass-X, 60, 140, 210), the rest of each another colour;
 *     TestCliff0's upper-left quarter is 120, 90, 200; TeamColor01 is 30, 190, 45;
 *   - Doodads.slk shows XTst in 200, 30, 170 (TFT 30, 220, 90); Water.slk's LSha draws 96 over 220, 40, 10 (TFT 128
 *     over 20, 240, 200);
 *   - UnitUI.slk gives nmrl a neutral building's icon (retail gives it none) and UnitAbilities.slk ngol Avul,Agld.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_minimap.h"
#include "games/warcraft-3/editor/ed_minimap.h"

#define TM_SLACK 12 // 8-bit levels; how far a pixel of a flat area may move through the saved JPEG at quality 40

/* An edition's fixture: its map, the copy it saves and what XTst and the water draw there. */
typedef struct {
    cstring_t expansion, map, saved;
    uint8_t grass[3]; /* Lgrs's base cells: Lords_Grass's, or The Frozen Throne's Lords_Grass-X's */
    uint8_t mark[3];  /* XTst's minimap colour */
    uint8_t water[3]; /* the ground at (6, 6), 150, 110, 60, under the water: blended twice when deep, once when not */
} tmEdition_t;

static tmEdition_t const tm_editions[] = {
    /* the water 60 deep: blended twice at 96 */
    { "0", TE_PATHING, "Maps\\Doc\\Minimap.w3m", { 40, 170, 50 }, { 200, 30, 170 }, { 193, 67, 29 } },
    /* 28 deep: once at 128 */
    { "1", TE_PATHING_TFT, "Maps\\Doc\\Minimap.w3x", { 60, 140, 210 }, { 30, 220, 90 }, { 85, 175, 130 } },
};

/* A pixel of a picture. */
static uint8_t const *TM_At(w3Image_t const *img, uint32_t x, uint32_t y) {
    return img->rgba + ((size_t)y * img->width + x) * 4;
}

/* A pixel is the colour within slack. */
static bool TM_Near(w3Image_t const *img, uint32_t x, uint32_t y, uint8_t const want[3], int slack) {
    uint8_t const *p = TM_At(img, x, y);
    FOR_LOOP(b, 3) if (abs((int)p[b] - (int)want[b]) > slack) return false;
    return true;
}

/* The tables as the editor reads them, the edition's. */
static bool TM_Tables(w3MinimapTables_t *t) {
    *t = (w3MinimapTables_t){ .read = Ed_PathTables()->read, .release = Ed_PathTables()->release };
    return W3_LoadMinimapTables(t);
}

/* The picture over the whole map (no margins), built from the open document and the tables: the ground, the cliff,
 * the water and XTst's mark in their colours, every pixel opaque. */
TEST(editor, minimap_draws_ground_cliffs_water_and_marks) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tmEdition_t const *te_e = &tm_editions[e];
        w3MinimapTables_t tables;
        Cvar_Set("fs_expansion", te_e->expansion);
        T_ASSERT(ex.Init(te_e->map));
        T_ASSERT(ed.doc.open && ed.doc.w3i);
        T_ASSERT(TM_Tables(&tables));
        T_ASSERT(tables.median == 0 && tables.blur == 0 && tables.noise == 0);
        w3iFile_t whole = *ed.doc.w3i;
        memset(whole.margins, 0, sizeof(whole.margins));
        w3Minimap_t in = { .w3e = ed.doc.w3e, .w3i = &whole, .doo = ed.doc.place[LAYER_DOODADS] };
        W3_MinimapFor(&tables, &in, ed.doc.path);
        w3Image_t *img = W3_BuildMinimap(&in);
        T_NOT_NULL(img);
        if (img) {
            T_ASSERT(img->width == W3_MINIMAP_SIZE && img->height == W3_MINIMAP_SIZE);
            T_ASSERT(TM_Near(img, 80, 208, te_e->grass, 0));                 /* (2, 1): Lgrs's base cells */
            T_ASSERT(TM_Near(img, 144, 112, (uint8_t[]){ 150, 110, 60 }, 0)); /* (4, 4): Ldrt's */
            T_ASSERT(TM_Near(img, 80, 48, (uint8_t[]){ 120, 90, 200 }, 0));  /* the cell under (2, 6): CLdi's quarter */
            T_ASSERT(TM_Near(img, 208, 48, te_e->water, 0));                 /* (6, 6) under water */
            T_ASSERT(TM_Near(img, 128, 144, te_e->mark, 0));                 /* XTst's middle, at 4, 3.5 */
            T_ASSERT(TM_Near(img, 144, 144, (uint8_t[]){ 150, 110, 60 }, 0)); /* half a tile right of it: (4, 3) */
            uint32_t opaque = 0;
            FOR_LOOP(i, W3_MINIMAP_SIZE * W3_MINIMAP_SIZE) opaque += img->rgba[i * 4 + 3] == 0xff;
            T_EQ(opaque, (uint32_t)(W3_MINIMAP_SIZE * W3_MINIMAP_SIZE));
        }
        free(img);
        W3_FreeMinimapTables(&tables);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* Along a playable area's shorter side the picture draws floor(side * 256 / longer side) pixels after a margin of
 * half the rest, rounded down, and leaves the margins transparent; an icon there is placed by (256 - 2 * margin) /
 * side pixels a tile. The gold mines and neutral buildings come first, the start locations after them, each in the
 * units' order; x rounds down, y up. */
TEST(editor, minimap_frames_a_long_map_and_orders_its_icons) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    w3MinimapTables_t tables;
    T_ASSERT(ex.Init(TE_PATHING));
    T_ASSERT(ed.doc.open && ed.doc.w3i && TM_Tables(&tables));
    w3iFile_t info = *ed.doc.w3i;
    info.margins[0] = 1, info.margins[1] = 0, info.margins[2] = 0, info.margins[3] = 2; /* 7 by 6 tiles: 219 rows */
    dooUnit_t units[3] = {
        { .id = MAKEFOURCC('s', 'l', 'o', 'c'), .player = 1 },
        { .id = MAKEFOURCC('n', 'g', 'o', 'l') },
        { .id = MAKEFOURCC('n', 'm', 'r', 'l') },
    };
    float const at[3][2] = { { TE_V(2) + 1, TE_V(3) - 1 }, { TE_V(5) + 1, TE_V(2) - 1 }, { TE_V(3.5f), TE_V(5.5f) } };
    FOR_LOOP(i, 3) units[i].pos[0] = at[i][0], units[i].pos[1] = at[i][1];
    unitsFile_t file = { .units = units };
    ARRAY_COUNT(file.units) = 3;
    w3Minimap_t in = { .w3e = ed.doc.w3e, .w3i = &info, .units = &file };
    W3_MinimapFor(&tables, &in, ed.doc.path);
    w3Image_t *img = W3_BuildMinimap(&in);
    T_NOT_NULL(img);
    if (img) {
        T_ASSERT(TM_At(img, 128, 17)[3] == 0 && TM_At(img, 128, 18)[3] == 0xff);   /* margin (256 - 219) / 2 = 18 */
        T_ASSERT(TM_At(img, 128, 236)[3] == 0xff && TM_At(img, 128, 237)[3] == 0); /* 18 + 219 rows */
        T_ASSERT(TM_At(img, 0, 128)[3] == 0xff && TM_At(img, 255, 128)[3] == 0xff); /* the longer side spans it */
    }
    mmpFile_t icons = { 0 };
    T_ASSERT(W3_BuildMinimapIcons(&in, &icons));
    T_EQ(ARRAY_COUNT(icons.icons), 3u);
    if (ARRAY_COUNT(icons.icons) == 3) {
        /* 256 / 7 pixels a tile across from x 1; (256 - 36) / 6 down from y 6, after the 18 rows of margin */
        mmpIcon_t const want[3] = {
            { W3_ICON_GOLD, 146, 165, { 0xff, 0xff, 0xff, 0xff } },  /* 4.0078 * 36.571 = 146.6; 18 + 4.0078 * 36.667 */
            { W3_ICON_NEUTRAL, 91, 37, { 0xff, 0xff, 0xff, 0xff } }, /* 2.5 * 36.571 = 91.4; 18 + 0.5 * 36.667 */
            { W3_ICON_START, 36, 129, { 45, 190, 30, 0xff } },       /* 1.0078 * 36.571; 18 + 3.0078 * 36.667 */
        };
        FOR_LOOP(i, 3) T_ASSERT(!memcmp(&icons.icons[i], &want[i], sizeof(want[i])));
    }
    free(icons.icons), free(img);
    W3_FreeMinimapTables(&tables);
    ex.Shutdown();
}

/* A picture with transparent margins is written as World Editor 1.29.2 writes war3mapMap.blp: BLP1, JPEG, a 572-byte
 * JPEG header at 156 and the frame at 1180, picture type 3 (5 without margins); it reads back near its pixels. */
TEST(editor, minimap_writes_world_editors_blp) {
    w3Image_t *img = malloc(sizeof(*img) + W3_MINIMAP_SIZE * W3_MINIMAP_SIZE * 4);
    T_NOT_NULL(img);
    if (!img) return;
    img->width = img->height = W3_MINIMAP_SIZE;
    FOR_LOOP(i, W3_MINIMAP_SIZE * W3_MINIMAP_SIZE) {
        uint8_t *p = img->rgba + i * 4;
        p[0] = 40, p[1] = 170, p[2] = 50, p[3] = i / W3_MINIMAP_SIZE < 16 ? 0 : 0xff;
    }
    FOR_LOOP(pass, 2) {
        uint8_t *blp = NULL;
        uint32_t size = 0, head[7], at[2], hdr;
        char err[160] = "";
        T_ASSERT(W3_WriteBLPJpeg(img, W3_MINIMAP_QUALITY, &blp, &size));
        T_ASSERT(blp && size > 1180);
        if (!blp || size <= 1180) {
            free(img), free(blp);
            return;
        }
        memcpy(head, blp, sizeof(head)), memcpy(at, blp + 28, sizeof(at)), memcpy(&hdr, blp + 156, sizeof(hdr));
        T_EQ(head[0], MAKEFOURCC('B', 'L', 'P', '1'));
        T_ASSERT(head[1] == 0 && head[3] == W3_MINIMAP_SIZE && head[4] == W3_MINIMAP_SIZE && head[6] == 0);
        T_EQ(head[5], pass ? 5u : 3u);
        T_EQ(at[0], 1180u);
        T_EQ(hdr, 572u);
        T_ASSERT(blp[160] == 0xff && blp[161] == 0xd8 && blp[1180] == 0xff && blp[1181] == 0xc0);
        T_ASSERT(blp[size - 2] == 0xff && blp[size - 1] == 0xd9);
        w3Image_t *back = W3_ReadBLP(blp, size, err, sizeof(err));
        T_NOT_NULL(back);
        if (back) {
            T_ASSERT(TM_Near(back, 128, 128, (uint8_t[]){ 40, 170, 50 }, 4));
            T_ASSERT((TM_At(back, 128, 4)[3] > 0xf0) == (pass == 1) && TM_At(back, 128, 128)[3] > 0xf0);
        }
        free(back), free(blp);
        FOR_LOOP(i, W3_MINIMAP_SIZE * 16) img->rgba[i * 4 + 3] = 0xff; /* again without margins */
    }
    free(img);
}

/* Moving three units into the playable area and saving writes a rebuilt minimap: the ground and XTst's mark in the
 * edition's colours, and the icons of the neutral building, the gold mine and the start location where they stand. */
TEST(editor, a_changed_map_is_saved_with_a_rebuilt_minimap) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tmEdition_t const *te_e = &tm_editions[e];
        Cvar_Set("fs_expansion", te_e->expansion);
        T_ASSERT(ex.Init(te_e->map));
        /* half a pixel off the grid, so x rounds down and y up: nmrl, ngol and the start location */
        float const to[3][2] = { { -63, -321 }, { 129, -257 }, { -127, -1 } };
        FOR_LOOP(i, 3) {
            float const from[2] = { Ed_Pos(LAYER_UNITS, 3 + i)[0], Ed_Pos(LAYER_UNITS, 3 + i)[1] };
            Ed_Move(LAYER_UNITS, 3 + i, from, to[i]);
        }
        TE_RemoveSaved(te_e->saved);
        T_ASSERT(Ed_SaveAs(te_e->saved));
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved(te_e->saved, &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *pic = W3Map_Find(&doc, "war3mapMap.blp"), *mmp = W3Map_Find(&doc, "war3map.mmp");
            w3Image_t *img = pic ? W3_ReadBLP(pic->bytes, ARRAY_COUNT(pic->bytes), err, sizeof(err)) : NULL;
            T_NOT_NULL(img);
            if (img) {
                T_ASSERT(img->width == W3_MINIMAP_SIZE && img->height == W3_MINIMAP_SIZE);
                T_ASSERT(TM_Near(img, 40, 200, te_e->grass, TM_SLACK));                 /* (2, 1): Lgrs */
                T_ASSERT(TM_Near(img, 150, 40, (uint8_t[]){ 150, 110, 60 }, TM_SLACK));  /* (4, 4): Ldrt */
                T_ASSERT(TM_Near(img, 128, 96, te_e->mark, TM_SLACK));                    /* XTst at 4, 3.5 */
            }
            free(img);
            mmpFile_t const *icons = mmp ? mmp->data : NULL;
            T_ASSERT(icons && ARRAY_COUNT(icons->icons) == 3);
            if (icons && ARRAY_COUNT(icons->icons) == 3) {
                mmpIcon_t const want[3] = {
                    { W3_ICON_NEUTRAL, 96, 225, { 0xff, 0xff, 0xff, 0xff } }, /* nmrl at 3.5078, 1.4922 */
                    { W3_ICON_GOLD, 192, 193, { 0xff, 0xff, 0xff, 0xff } },   /* ngol at 5.0078, 1.9922 */
                    { W3_ICON_START, 64, 65, { 45, 190, 30, 0xff } },         /* player 1 at 3.0078, 3.9922 */
                };
                FOR_LOOP(i, 3) T_ASSERT(!memcmp(&icons->icons[i], &want[i], sizeof(want[i])));
            }
            W3Map_Free(&doc);
        }
        free(saved);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* A map saved unchanged, or after an edit undone, is the archive it was read from byte for byte: its minimap too. */
TEST(editor, an_unchanged_map_keeps_its_minimap) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(TE_PATHING));
    TE_RemoveSaved("Maps\\Doc\\Minimap.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Minimap.w3m"));
    T_ASSERT(TE_SameAs("Maps\\Doc\\Minimap.w3m", TE_PATHING));
    float const from[2] = { Ed_Pos(LAYER_UNITS, 5)[0], Ed_Pos(LAYER_UNITS, 5)[1] }, to[2] = { 0, 0 };
    Ed_Move(LAYER_UNITS, 5, from, to);
    Ed_Undo();
    T_ASSERT(Ed_Save());
    T_ASSERT(TE_SameAs("Maps\\Doc\\Minimap.w3m", TE_PATHING));
    ex.Shutdown();
}
