/*
 * test_editor_regions.c - the Region and Camera palettes, their dialogs and edits (games/warcraft-3/editor/ed_region.c,
 * ed_camera.c, games/warcraft-3/common/w3_regions.c, docs/editor/regions-and-cameras.md), with test_editor.h's hand,
 * on the pathing maps Maps\Editor\Pathing.w3m and .w3x (tools/wc3fixturegen.py pathing, pathing-tft): war3map.w3r holds
 * "Region 000" (-512, -256 to -256, 256; blue; sound gg_snd_Rain) and "Region 001" (-256, -256 to 0, 256; blue and
 * green; weather RAhr), war3map.w3c "Camera 001" and "Camera 002" (both on 128, -256: rotation 90, angle of attack
 * 304, distance 1650, field of view 70, far clipping 5000), war3map.w3s the sound gg_snd_Rain. The fixture data
 * (resources-src/EditorData) differs per edition and from retail: strings with -R and -X, [RegionBrushes] and
 * RegionIcon icons of their own, RegionPropsDialog, CameraPropsDialog, ColorDialog and StandardEditBox numbers moved
 * off retail's (by 3 more in The Frozen Throne, whose CameraPropsDialog is 30 taller again to hold its wider rows).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_region.h"

#define TR_NEAR 8.0f // world units; how far a target put by a pointer drag may lie from the point the drag aimed at

/* An edition's fixture: its map, where the tests save it, the strings' suffix letter, how far its layout numbers lie
 * from Reign of Chaos's fixture's. */
typedef struct {
    cstring_t expansion, map, saved;
    char letter;
    int32_t shift;
} trEdition_t;

static trEdition_t const tr_editions[] = {
    { "0", TE_PATHING, "Maps\\Doc\\Regions.w3m", 'R', 0 },
    { "1", TE_PATHING_TFT, "Maps\\Doc\\Regions.w3x", 'X', 3 },
};

static trEdition_t const *tr_e; /* the edition a step runs in */
static uint32_t tr_strokes;     /* outlined polygons of a frame before a drag */

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TR_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = tr_e->letter;
    return s;
}

static w3rRegion_t *TR_Region(uint32_t i) { return &((w3rRegion_t *)Ed_List(LAYER_REGIONS)->recs)[i]; }
static w3cCamera_t *TR_Camera(uint32_t i) { return &((w3cCamera_t *)Ed_List(LAYER_CAMERAS)->recs)[i]; }
static uint32_t TR_Count(edLayer_t layer) { return ed.doc.open ? ARRAY_COUNT(Ed_List(layer)->recs) : 0; }
static bool TR_Rect(w3rRegion_t const *r, float l, float b, float rt, float t) {
    return r->rect[0] == l && r->rect[1] == b && r->rect[2] == rt && r->rect[3] == t;
}
static bool TR_Last(edCmdKind_t kind, edLayer_t layer) {
    edCmd_t const *cmd = Ed_UndoCmd();
    return cmd && cmd->kind == kind && cmd->layer == layer;
}

/* A world point's place in the window, false when it is off the view. */
static bool TR_At(float x, float y, struct nk_vec2 *p) { return Ed_Project(x, y, 0, p); }

/* The middle of a dialog field, from the label drawn as text before it: the field's offset from the label is the
 * layout's (parts label and edit). */
static bool TR_Field(cstring_t text, edRegionPart_t label, edRegionPart_t edit, float *x, float *y) {
    teText_t const *t = TE_Find(text);
    edRect_t const l = edr.parts[label], f = edr.parts[edit];
    if (!t) return false;
    *x = t->rect.x + (float)(f.x - l.x) + (float)f.w / 2, *y = t->rect.y + (float)(f.y - l.y) + (float)f.h / 2;
    return true;
}

/* A map saved at path read back through the codecs: its regions and cameras, NULL when unread. The caller frees doc
 * and data. */
static bool TR_Saved(cstring_t path, w3MapDoc_t *doc, uint8_t **data, w3rFile_t **w3r, w3cFile_t **w3c) {
    uint32_t size = 0;
    char err[160] = "";
    *data = TE_ReadSaved(path, &size);
    if (!*data || !W3Map_Open(doc, *data, size, err, sizeof(err))) return free(*data), *data = NULL, false;
    W3Map_Decode(doc);
    w3MapFile_t const *r = W3Map_Find(doc, "war3map.w3r"), *c = W3Map_Find(doc, "war3map.w3c");
    *w3r = r ? r->data : NULL, *w3c = c ? c->data : NULL;
    return *w3r && *w3c;
}

/* ------------------------------------------------------------------------------------------------ the rules */

/* A drawn region's edges go to the 32-unit grid outward, at least a step wide and high, in either drag direction; a
 * new one's index is one past the highest, its name "<word> NNN" of it and its colour World Editor's; a new camera
 * counts on from the highest "<word> NNN" of its word, from 001, with near clipping 100 and no roll. Each keeps the
 * rules maptool -regions and -cameras check the 1.29.2 maps by, and breaking one is seen. */
TEST(editor, new_regions_and_cameras_follow_world_editor) {
    float rect[4];
    W3_RegionRect((float[]){ 180, -70 }, (float[]){ 70, -180 }, rect);
    T_ASSERT(rect[0] == 64 && rect[1] == -192 && rect[2] == 192 && rect[3] == -64);
    W3_RegionRect((float[]){ 40, 40 }, (float[]){ 40, 40 }, rect); /* a click: the cell under it */
    T_ASSERT(rect[0] == 32 && rect[1] == 32 && rect[2] == 64 && rect[3] == 64);
    W3_RegionRect((float[]){ 64, 64 }, (float[]){ 64, 64 }, rect); /* on a grid line: a step from it */
    T_ASSERT(rect[2] - rect[0] == W3_REGION_GRID && rect[3] - rect[1] == W3_REGION_GRID);
    T_EQ(W3_RegionSnap(47.9f), 32.0f);
    T_EQ(W3_RegionSnap(-48.1f), -64.0f);

    w3rRegion_t regions[2] = { { .rect = { 0, 0, 64, 64 }, .index = 4 }, { .rect = { 0, 0, 32, 32 }, .index = 7 } };
    w3rFile_t w3r = { .version = 5, .regions = regions };
    ARRAY_COUNT(w3r.regions) = 2;
    w3rRegion_t r;
    T_ASSERT(W3_NewRegion(&w3r, "Gebiet", (float[]){ -64, -32, 32, 96 }, &r));
    T_EQ(r.index, 8u);
    T_STREQ(r.name, "Gebiet 008");
    T_ASSERT(!memcmp(r.color, w3_region_color, 4) && r.color[3] == W3_REGION_END && !r.weather && !r.sound);
    T_ASSERT(TR_Rect(&r, -64, -32, 32, 96));
    regions[1] = r;
    uint32_t const weather = FS_SLKKey("RAhr");
    w3RegionSite_t const site = { .weather = &weather, .num_weather = 1 };
    T_EQ(W3_RegionCheck(&w3r, 1, &site), 0u);
    regions[1].rect[0] = -60, regions[1].index = 4, regions[1].color[3] = 0, regions[1].weather = FS_SLKKey("RLlr");
    regions[1].sound = "gg_snd_None";
    uint32_t const all = 1u << W3_RR_GRID | 1u << W3_RR_INDEX | 1u << W3_RR_END | 1u << W3_RR_WEATHER | 1u << W3_RR_SOUND;
    T_EQ(W3_RegionCheck(&w3r, 1, &site), all);
    regions[1].rect[2] = -40; /* 20 wide */
    T_ASSERT(W3_RegionCheck(&w3r, 1, &site) & 1u << W3_RR_SIZE);
    free(r.name);

    w3cCamera_t cameras[3] = { { .name = "Kamera 004" }, { .name = "Kamera 12" }, { .name = "Camera 009" } };
    w3cFile_t w3c = { .cameras = cameras };
    ARRAY_COUNT(w3c.cameras) = 3;
    w3cCamera_t const view = { .target = { 1, 2 }, .zoffset = 0, .rotation = 45, .aoa = 300, .distance = 1200,
                               .roll = 5, .fov = 80, .farz = 4000, .nearz = 16, .local = { 1, 2, 3 } };
    w3cCamera_t c;
    T_ASSERT(W3_NewCamera(&w3c, "Kamera", &view, &c));
    T_STREQ(c.name, "Kamera 005"); /* "Kamera 12" is no "<word> NNN" and "Camera 009" another word's */
    T_ASSERT(c.target[0] == 1 && c.target[1] == 2 && c.rotation == 45 && c.aoa == 300 && c.distance == 1200);
    T_ASSERT(c.fov == 80 && c.farz == 4000 && c.nearz == W3_CAMERA_NEAR && c.roll == 0);
    T_ASSERT(!c.local[0] && !c.local[1] && !c.local[2]);
    T_EQ(W3_CameraCheck(&c), 0u);
    free(c.name);
    T_ASSERT(W3_NewCamera(NULL, "Kamera", &view, &c));
    T_STREQ(c.name, "Kamera 001");
    free(c.name);
    T_EQ(W3_CameraCheck(&view), (1u << W3_CR_NEAR) | (1u << W3_CR_ROLL));
    T_ASSERT(fabsf(W3_CameraAuthoredFov(W3_CameraVerticalFov(70)) - 70) < 0.001f);
}

/* Each edition's strings, dialog layouts, Add button and RegionIcon come from its own World Editor files: a field
 * given only a width takes [StandardEditBox]'s height. A new region and camera are each one edit that the map keeps
 * through a save; undone, the map saves as the archive was read; a camera's view sets the editor's and back. */
TEST(editor, regions_and_cameras_read_their_data_and_save) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, sizeof(tr_editions) / sizeof(*tr_editions)) {
        tr_e = &tr_editions[e];
        int32_t const d = tr_e->shift;
        Cvar_Set("fs_expansion", tr_e->expansion);
        T_ASSERT(ex.Init(tr_e->map));
        T_STREQ(edr.text[R_REGION], TR_S("Gebiet-?"));
        T_STREQ(edr.text[R_TARGX], TR_S("Ziel X-?"));
        T_STREQ(edr.text[R_CAMERA_COPY], TR_S("Kamera auf aktuelle Sicht festlegen-?"));
        T_STREQ(Ed_Text(S_MENU_CAMERAS), TR_S("Kameras-?"));
        T_STREQ(Ed_Text(S_UNDO_MODIFY_REGION), TR_S("Gebiete modifizieren-?"));
        edRect_t const *p = edr.parts;
        T_ASSERT(p[RP_DLG].w == 230 + d && p[RP_DLG].h == 290 + d && p[CP_DLG].w == 260 + d && p[CD_DLG].h == 130 + d);
        T_ASSERT(p[RP_MINX].x == 74 + d && p[RP_MINX].y == 57 + d && p[RP_MINX].w == 44 + d);
        T_EQ(edr.values[RV_EDIT_H], 19 + d);
        T_EQ(p[RP_MINX].h, 19 + d); /* MinXEditWidth only: [StandardEditBox] Height */
        T_ASSERT(p[CP_EDIT].x == 122 + d && p[CP_EDIT].w == 54 + d && p[CP_EDIT].h == 19 + d);
        T_ASSERT(p[CP_ROW].x == 12 + d && p[CP_ROW].y == 68 + d && edr.values[RV_ROW_H] == 23 + d);
        T_ASSERT(p[RP_WEATHER_CHECK].x == 12 + d && p[CD_RED].w == 28 + d);
        T_ASSERT(strstr(edr.icon, TR_S("TestRegion-?.blp")) && edr.icon_gl);
        T_EQ(ed.pal[PAL_REGION].count, 1u);
        T_STREQ(ed.pal[PAL_REGION].rows[0].text, TR_S("Hinzufügen-?"));
        T_ASSERT(strstr(ed.pal[PAL_REGION].rows[0].icon, TR_S("TestLocation-?")));
        T_EQ(TR_Count(LAYER_REGIONS), 2u);
        T_EQ(TR_Count(LAYER_CAMERAS), 2u);

        w3rRegion_t r;
        w3cCamera_t c, view;
        T_ASSERT(W3_NewRegion(ed.doc.place[LAYER_REGIONS], edr.text[R_REGION], (float[]){ 64, -192, 192, -64 }, &r));
        T_ASSERT(Ed_Place(LAYER_REGIONS, &r));
        T_ASSERT(TR_Last(CMD_PLACE, LAYER_REGIONS));
        T_STREQ(TR_Region(2)->name, TR_S("Gebiet-? 002"));
        T_EQ(TR_Region(2)->index, 2u);
        Ed_ViewCamera(&view);
        T_ASSERT(W3_NewCamera(ed.doc.place[LAYER_CAMERAS], edr.text[R_CAMERA], &view, &c));
        T_ASSERT(Ed_Place(LAYER_CAMERAS, &c));
        T_STREQ(TR_Camera(2)->name, TR_S("Kamera-? 001"));
        T_EQ(W3_CameraCheck(TR_Camera(2)), 0u);
        T_ASSERT(W3_CopyRegion(TR_Region(0), &r));
        r.rect[2] = -128, r.weather = FS_SLKKey("RLlr");
        Ed_Modify(LAYER_REGIONS, 0, &r);
        T_ASSERT(TR_Last(CMD_MODIFY, LAYER_REGIONS) && TR_Rect(TR_Region(0), -512, -256, -128, 256));
        Ed_Delete(LAYER_CAMERAS, 0);
        T_ASSERT(TR_Last(CMD_DELETE, LAYER_CAMERAS) && TR_Count(LAYER_CAMERAS) == 2);
        T_EQ(ed.doc.count, 4u);

        Ed_SetView(TR_Camera(0)); /* Camera 002: 90 degrees round, 304 up */
        T_ASSERT(ed.cam.pos.x == 128 && ed.cam.pos.y == -256 && ed.cam.dist == 1650);
        Ed_ViewCamera(&view);
        T_ASSERT(view.rotation == 90 && view.aoa == 304 && fabsf(view.fov - 70) < 0.001f);

        FOR_LOOP(i, 4) Ed_Undo();
        T_EQ(TR_Count(LAYER_REGIONS), 2u);
        T_ASSERT(TR_Rect(TR_Region(0), -512, -256, -256, 256) && !TR_Region(0)->weather);
        TE_RemoveSaved(tr_e->saved);
        T_ASSERT(Ed_SaveAs(tr_e->saved));
        T_ASSERT(TE_SameAs(tr_e->saved, tr_e->map)); /* every edit undone: the archive as read */

        FOR_LOOP(i, 4) Ed_Redo();
        TE_RemoveSaved(tr_e->saved);
        T_ASSERT(Ed_SaveAs(tr_e->saved));
        w3MapDoc_t doc;
        uint8_t *data = NULL;
        w3rFile_t *w3r = NULL;
        w3cFile_t *w3c = NULL;
        T_ASSERT(TR_Saved(tr_e->saved, &doc, &data, &w3r, &w3c));
        if (data) {
            T_ASSERT(w3r && ARRAY_COUNT(w3r->regions) == 3 && w3c && ARRAY_COUNT(w3c->cameras) == 2);
            if (w3r && ARRAY_COUNT(w3r->regions) == 3) {
                T_ASSERT(TR_Rect(&w3r->regions[0], -512, -256, -128, 256));
                T_EQ(w3r->regions[0].weather, FS_SLKKey("RLlr"));
                T_STREQ(w3r->regions[2].name, TR_S("Gebiet-? 002"));
                T_ASSERT(TR_Rect(&w3r->regions[2], 64, -192, 192, -64) && w3r->regions[2].index == 2);
            }
            if (w3c && ARRAY_COUNT(w3c->cameras) == 2) {
                T_STREQ(w3c->cameras[0].name, "Camera 002");
                T_STREQ(w3c->cameras[1].name, TR_S("Kamera-? 001"));
                T_EQ(w3c->cameras[1].nearz, W3_CAMERA_NEAR);
            }
            W3Map_Free(&doc);
        }
        free(data);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* ------------------------------------------------------------------------------------------------ by mouse */

/* The Region palette by mouse and keyboard: R brings it with the map's regions listed; its Add button chosen, a drag
 * draws a region (outlined while dragged) placed on the grid with World Editor's name, index and colour; Escape puts
 * Add down; a press in the region selects it and drags it by grid steps, one on its right side resizes it; the Edit
 * menu takes the resize back and Ctrl+Y brings it again; Delete removes it. Each is one edit. */
static void TR_StepRegions(void) {
    struct nk_vec2 p;
    float x, y;
    uint32_t const count = TR_Count(LAYER_REGIONS);
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_r, 0), te.stage++; break;
    case 1:
        if (!TE_Find(TR_S("Gebiet-Palette-?"))) break;
        T_EQ(edd.palette, PALETTE_REGIONS);
        T_ASSERT(TE_Find("Region 000") && TE_Find("Region 001"));
        if (TE_Icon(TR_S("TestLocation-?"), &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 2:
        if (!edr.add || !TR_At(70, -70, &p)) break;
        tr_strokes = te.strokes;
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 3:
        T_ASSERT(ed.drag == DRAG_OBJECT && edr.grab == GRAB_NEW);
        if (TR_At(180, -180, &p)) TE_Move(p.x, p.y), te.stage++;
        break;
    case 4:
        T_EQ(te.strokes, tr_strokes + 1); /* the region the drag draws */
        TE_Up(), te.stage++;
        break;
    case 5:
        if (count != 3) break;
        T_ASSERT(TR_Rect(TR_Region(2), 64, -192, 192, -64));
        T_STREQ(TR_Region(2)->name, TR_S("Gebiet-? 002"));
        T_ASSERT(TR_Region(2)->index == 2 && !memcmp(TR_Region(2)->color, w3_region_color, 4));
        T_ASSERT(!TR_Region(2)->weather && (!TR_Region(2)->sound || !TR_Region(2)->sound[0]));
        T_ASSERT(ed.doc.count == 1 && TR_Last(CMD_PLACE, LAYER_REGIONS));
        T_ASSERT(edr.add); /* still chosen: the next drag draws another */
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 6:
        T_ASSERT(!edr.add && TE_Find(TR_S("Gebiet-? 002")));
        if (TR_At(128, -128, &p)) TE_Down(p.x, p.y), te.stage++;
        break;
    case 7:
        T_ASSERT(ed.drag == DRAG_OBJECT && edr.grab == GRAB_MOVE);
        T_ASSERT(ed.sel.layer == LAYER_REGIONS && ed.sel.index == 2);
        if (TR_At(128 + 70, -128 + 3, &p)) TE_Move(p.x, p.y), te.stage++;
        break;
    case 8: TE_Up(), te.stage++; break;
    case 9:
        T_ASSERT(TR_Rect(TR_Region(2), 128, -192, 256, -64)); /* 70 to the right: two grid steps */
        T_ASSERT(ed.doc.count == 2 && TR_Last(CMD_MODIFY, LAYER_REGIONS));
        if (TR_At(256, -128, &p)) TE_Down(p.x, p.y), te.stage++;
        break;
    case 10:
        T_ASSERT(edr.grab == GRAB_EDGES && edr.edges == 1u << 2); /* the right side */
        if (TR_At(330, -128, &p)) TE_Move(p.x, p.y), te.stage++;
        break;
    case 11: TE_Up(), te.stage++; break;
    case 12:
        T_ASSERT(TR_Rect(TR_Region(2), 128, -192, 320, -64));
        T_EQ(ed.doc.count, 3u);
        if (TE_Click(TR_S("Bearbeiten-?"))) te.stage++;
        break;
    case 13: if (TE_Click(TR_S("Rückgängig-?: Gebiete modifizieren-?"))) te.stage++; break;
    case 14:
        if (TR_Region(2)->rect[2] != 256) break;
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 15:
        T_EQ(TR_Region(2)->rect[2], 320.0f);
        T_ASSERT(ed.sel.layer == LAYER_REGIONS && ed.sel.index == 2);
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 16:
        T_ASSERT(count == 2 && TR_Last(CMD_DELETE, LAYER_REGIONS) && !TE_Find(TR_S("Gebiet-? 002")));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 17: if (TE_Click(TR_S("Nein-?"))) te.stage++; break; /* the edits are still there: quit without saving */
    }
}

TEST(editor, draws_moves_and_resizes_regions_by_mouse) {
    FOR_LOOP(e, sizeof(tr_editions) / sizeof(*tr_editions)) {
        tr_e = &tr_editions[e];
        TE_Begin(TR_StepRegions);
        Cvar_Set("fs_expansion", tr_e->expansion);
        TE_Run(tr_e->map);
        T_EQ(te.stage, 18u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* RegionPropsDialog by mouse and keyboard: the list's right button brings World Editor's context menu, whose Edit
 * Region Properties opens the dialog on Region 000 with its edges, name, sound and no weather; a new name, the
 * weather checked with the second effect, the sound unchecked and red 200 from ColorDialog are one edit on OK. Undone,
 * the map saves as read; the menu's Rename asks for a name (spaces only are refused with World Editor's warning). */
static void TR_StepRegionProps(void) {
    float x, y;
    teText_t const *t;
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_r, 0), te.stage++; break;
    case 1:
        if (!(t = TE_Find("Region 000"))) break;
        TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_RIGHT, 1), te.release = true;
        te.stage++;
        break;
    case 2:
        if (!TE_Find(TR_S("Gebiet ansehen-?"))) break;
        T_ASSERT(TE_Find(TR_S("Gebiet umbenennen-?")) && TE_Find(TR_S("Gebiet löschen-?")));
        if (TE_Click(TR_S("Gebiet-Eigenschaften bearbeiten-?"))) te.stage++;
        break;
    case 3:
        if (!TE_Find(TR_S("Gebiet-Eigenschaften-?"))) break;
        T_ASSERT(ed.dialog == DLG_REGION && edr.edit == 0);
        T_ASSERT(TE_Find("-512.00") && TE_Find("256.00") && TE_Find(TR_S("Links-?")) && TE_Find(TR_S("Oben-?")));
        T_ASSERT(TE_Find("gg_snd_Rain") && edr.sound && !edr.weather);
        T_ASSERT(TE_Icon(TR_S("TestRegion-?.blp"), &x, &y) > 0);
        if (TE_Click("Region 000")) te.stage++; /* the dialog's name field, drawn over the list */
        break;
    case 4: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 5: TE_Type(TR_S("Regen-?")), te.stage++; break;
    case 6: if (TE_Click(TR_S("Wettereffekt-?"))) te.stage++; break;
    case 7: if (edr.weather && TE_Click(TR_S("Ashenvale-Regen (stark)-?"))) te.stage++; break;
    case 8: if (TE_Click(TR_S("Lordaeron-Regen (leicht)-?"))) te.stage++; break;
    case 9: if (edr.weather_at == 1 && TE_Click(TR_S("Umgebungsgeräusch-?"))) te.stage++; break;
    case 10: if (!edr.sound && TE_Click(TR_S("Farbe wählen-?"))) te.stage++; break;
    case 11:
        if (ed.dialog != DLG_COLOR || !TR_Field(TR_S("Rot-?"), CD_RED_LABEL, CD_RED, &x, &y)) break;
        T_ASSERT(TE_Find(TR_S("Wählen Sie eine Farbe-?")) && !strcmp(edr.rgb[0], "0") && !strcmp(edr.rgb[2], "255"));
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 12: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 13: TE_Type("200"), te.stage++; break;
    case 14: if (TE_Click(TR_S("OK-?"))) te.stage++; break;
    case 15:
        if (ed.dialog != DLG_REGION) break;
        T_ASSERT(edr.color[2] == 200 && edr.color[0] == 255);
        T_EQ(ed.doc.count, 0u);
        if (TE_Click(TR_S("OK-?"))) te.stage++;
        break;
    case 16: {
        w3rRegion_t const *r = TR_Region(0);
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && TR_Last(CMD_MODIFY, LAYER_REGIONS));
        T_STREQ(r->name, TR_S("Regen-?"));
        T_ASSERT(r->weather == FS_SLKKey("RLlr") && (!r->sound || !r->sound[0]));
        T_ASSERT(r->color[0] == 255 && r->color[1] == 0 && r->color[2] == 200 && r->color[3] == 255);
        T_ASSERT(TR_Rect(r, -512, -256, -256, 256) && r->index == 0);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 17:
        T_STREQ(TR_Region(0)->name, "Region 000");
        TE_RemoveSaved(tr_e->saved);
        T_ASSERT(Ed_SaveAs(tr_e->saved) && TE_SameAs(tr_e->saved, tr_e->map));
        if (!(t = TE_Find("Region 001"))) break;
        TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_RIGHT, 1), te.release = true;
        te.stage++;
        break;
    case 18: if (TE_Click(TR_S("Gebiet umbenennen-?"))) te.stage++; break;
    case 19:
        if (!TE_Find(TR_S("Neuen Gebietsnamen eingeben-?"))) break;
        T_ASSERT(ed.dialog == DLG_RENAME && edr.layer == LAYER_REGIONS && edr.edit == 1);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 20: TE_Type("   "), te.stage++; break;
    case 21: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 22:
        T_ASSERT(ed.dialog == DLG_RENAME && ed.doc.done == 0); /* the properties edit undone, no new one */
        T_STREQ(ed.status, TR_S("Gebietsnamen brauchen ein Zeichen, das kein Leerzeichen ist.-?"));
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 23: TE_Type(TR_S("Fluss-?")), te.stage++; break;
    case 24: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 25:
        T_ASSERT(ed.dialog == DLG_NONE && ed.doc.done == 1 && TR_Last(CMD_MODIFY, LAYER_REGIONS));
        T_STREQ(TR_Region(1)->name, TR_S("Fluss-?"));
        T_ASSERT(TR_Region(1)->weather == FS_SLKKey("RAhr") && TR_Rect(TR_Region(1), -256, -256, 0, 256));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 26: if (TE_Click(TR_S("Nein-?"))) te.stage++; break;
    }
}

TEST(editor, region_properties_and_rename_by_mouse) {
    FOR_LOOP(e, sizeof(tr_editions) / sizeof(*tr_editions)) {
        tr_e = &tr_editions[e];
        TE_Begin(TR_StepRegionProps);
        Cvar_Set("fs_expansion", tr_e->expansion);
        TE_Run(tr_e->map);
        T_EQ(te.stage, 27u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The Camera palette by mouse and keyboard: the Layer menu brings it, View Selected Camera and Set Camera to Current
 * View greyed without a camera; Create Camera makes one of the view, numbered from 001 after World Editor's word; a
 * press on the cameras' target selects the later and drags it; View Selected Camera turns the view to it, and after a
 * pan Set Camera to Current View gives it the view. A double click on Camera 001 opens CameraPropsDialog, its rows
 * CamValRowHeight apart; a new distance and the preview are one edit on OK, Ctrl+Z takes it back. */
static void TR_StepCameras(void) {
    struct nk_vec2 p;
    float x, y;
    teText_t const *t, *u;
    uint32_t const count = TR_Count(LAYER_CAMERAS);
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TR_S("Ebene-?"))) te.stage++; break;
    case 1: if (TE_Click(TR_S("Kameras-?"))) te.stage++; break;
    case 2:
        if (!TE_Find(TR_S("Kamera-Palette-?"))) break;
        T_EQ(edd.palette, PALETTE_CAMERAS);
        T_ASSERT(TE_Find("Camera 001") && TE_Find("Camera 002") && TE_Marker(LAYER_CAMERAS, 0) > 0);
        T_ASSERT(TE_Grey(TR_S("Gewählte Kamera ansehen-?")) && TE_Grey(TR_S("Kamera auf aktuelle Sicht festlegen-?")));
        if (TE_Click(TR_S("Kamera erstellen-?"))) te.stage++;
        break;
    case 3: {
        w3cCamera_t view;
        if (count != 3 || !TR_At(128, -256, &p)) break;
        Ed_ViewCamera(&view);
        w3cCamera_t const *c = TR_Camera(2);
        T_STREQ(c->name, TR_S("Kamera-? 001"));
        T_ASSERT(c->target[0] == view.target[0] && c->target[1] == view.target[1] && c->rotation == view.rotation);
        T_ASSERT(c->aoa == view.aoa && c->distance == view.distance && c->fov == view.fov && c->farz == view.farz);
        T_ASSERT(W3_CameraCheck(c) == 0 && ed.doc.count == 1 && TR_Last(CMD_PLACE, LAYER_CAMERAS));
        TE_Down(p.x, p.y), te.stage++;
        break;
    }
    case 4:
        T_ASSERT(ed.drag == DRAG_OBJECT && edr.grab == GRAB_CAMERA);
        T_ASSERT(ed.sel.layer == LAYER_CAMERAS && ed.sel.index == 1); /* both on one target: the later */
        if (TR_At(200, -200, &p)) TE_Move(p.x, p.y), te.stage++;
        break;
    case 5: TE_Up(), te.stage++; break;
    case 6:
        T_ASSERT(fabsf(TR_Camera(1)->target[0] - 200) < TR_NEAR && fabsf(TR_Camera(1)->target[1] + 200) < TR_NEAR);
        T_ASSERT(TR_Camera(0)->target[0] == 128 && TR_Camera(0)->target[1] == -256);
        T_ASSERT(ed.doc.count == 2 && TR_Last(CMD_MODIFY, LAYER_CAMERAS));
        if (TE_Click(TR_S("Gewählte Kamera ansehen-?"))) te.stage++;
        break;
    case 7:
        T_ASSERT(ed.cam.pos.x == TR_Camera(1)->target[0] && ed.cam.pos.y == TR_Camera(1)->target[1]);
        T_ASSERT(ed.cam.dist == 1650 && ed.cam.angles.z == 0); /* rotation 90: yaw 0 */
        T_FEQ(ed.cam.fov, 34.3f, 0.001f);
        /* Pan on empty ground inside the tighter 70° camera. (-300,300) now lies under the palette. */
        if (TR_At(-100, 100, &p)) TE_Down(p.x, p.y), te.stage++;
        break;
    case 8:
        T_EQ(ed.drag, DRAG_PAN);
        TE_Move(te.mx + 60, te.my + 30), te.stage++;
        break;
    case 9: TE_Up(), te.stage++; break;
    case 10:
        if (ed.cam.pos.x == TR_Camera(1)->target[0]) break;
        T_EQ(ed.sel.index, -1); /* a press off the cameras lets the selection go */
        T_ASSERT(TE_Grey(TR_S("Kamera auf aktuelle Sicht festlegen-?")));
        if (TE_Click("Camera 002")) te.stage++;
        break;
    case 11:
        T_ASSERT(ed.sel.layer == LAYER_CAMERAS && ed.sel.index == 1);
        if (TE_Click(TR_S("Kamera auf aktuelle Sicht festlegen-?"))) te.stage++;
        break;
    case 12:
        T_ASSERT(ed.doc.count == 3 && TR_Last(CMD_MODIFY, LAYER_CAMERAS));
        T_ASSERT(TR_Camera(1)->target[0] == ed.cam.pos.x && TR_Camera(1)->target[1] == ed.cam.pos.y);
        T_ASSERT(TR_Camera(1)->nearz == W3_CAMERA_NEAR && !strcmp(TR_Camera(1)->name, "Camera 002"));
        if (!(t = TE_Find("Camera 001"))) break;
        TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_LEFT, 2), te.release = true;
        te.stage++;
        break;
    case 13:
        if (!TE_Find(TR_S("Kamera-Eigenschaften-?"))) break;
        T_ASSERT(ed.dialog == DLG_CAMERA && edr.edit == 0);
        T_ASSERT(TE_Find("1650.00") && TE_Find("304.00") && TE_Find("5000.00") && TE_Find(TR_S("Kameraname-?")));
        t = TE_Find(TR_S("Ziel X-?")), u = TE_Find(TR_S("Ziel Y-?"));
        T_ASSERT(t && u && fabsf(u->rect.y - t->rect.y - (float)edr.values[RV_ROW_H]) < 1);
        if (TR_Field(TR_S("Entfernung-?"), CP_LABEL, CP_EDIT, &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 14: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 15: TE_Type("2000"), te.stage++; break;
    case 16: if (TE_Click(TR_S("Werte-Vorschau im Hauptfenster-?"))) te.stage++; break;
    case 17:
        if (!edr.preview) break;
        T_ASSERT(ed.cam.pos.x == 128 && ed.cam.pos.y == -256 && ed.cam.dist == 2000); /* the fields' camera */
        T_EQ(ed.doc.count, 3u);
        if (TE_Click(TR_S("OK-?"))) te.stage++;
        break;
    case 18: {
        w3cCamera_t const *c = TR_Camera(0);
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 4 && TR_Last(CMD_MODIFY, LAYER_CAMERAS) && c->distance == 2000);
        T_ASSERT(c->target[0] == 128 && c->rotation == 90 && c->aoa == 304 && c->fov == 70 && c->farz == 5000);
        T_STREQ(c->name, "Camera 001");
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 19:
        T_EQ(TR_Camera(0)->distance, 1650.0f);
        T_ASSERT(ed.sel.layer == LAYER_CAMERAS && ed.sel.index == 0);
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 20:
        T_ASSERT(count == 2 && TR_Last(CMD_DELETE, LAYER_CAMERAS) && !strcmp(TR_Camera(0)->name, "Camera 002"));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 21: if (TE_Click(TR_S("Nein-?"))) te.stage++; break;
    }
}

TEST(editor, creates_moves_and_edits_cameras_by_mouse) {
    FOR_LOOP(e, sizeof(tr_editions) / sizeof(*tr_editions)) {
        tr_e = &tr_editions[e];
        TE_Begin(TR_StepCameras);
        Cvar_Set("fs_expansion", tr_e->expansion);
        TE_Run(tr_e->map);
        T_EQ(te.stage, 22u);
    }
    Cvar_Set("fs_expansion", "0");
}
