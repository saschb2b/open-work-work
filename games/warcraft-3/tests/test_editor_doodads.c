/*
 * test_editor_doodads.c - the Doodad palette and placing doodads and destructables
 * (games/warcraft-3/editor/ed_doodad.c, games/warcraft-3/common/w3_placing.c, docs/editor/placement.md), with
 * test_editor.h's hand, on the pathing maps Maps\Editor\Pathing.w3m and .w3x (tools/wc3fixturegen.py pathing,
 * pathing-tft; tileset L, ground z 0, (2, 6) a layer up, x and y 5-8 under water 60 deep by Reign of Chaos's LSha and
 * 28 by The Frozen Throne's, creation numbers 0-4). The fixture tables (resources-src/EditorData) differ per edition
 * and from retail:
 *   - Doodads.slk: XTst (Q, L) random facing and scale, 4 by 4 wall; XFix (Q, A and L) fixedRot 90, defScale 1.3 (TFT
 *     180, 1.4), XOdd.tga 2 by 6; XRoc (Q, A and N); XNon (K, *) floats, no pathing texture; TFT's XTft (K, version 1);
 *   - DestructableData.slk: XBrg (T, *) a bridge with an EditorSuffix; XBar (T, L); their names, and XNon's, in
 *     WorldEditGameStrings.txt;
 *   - [DoodadCategories] Q, QQ (no letter), K and [DestructibleCategories] T; TFT K, Q and T, B; the palette opens
 *     on [WorldEditMisc]'s DefaultDoodadCategory, K and in TFT T (test_editor_doodadset.c).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"

#define TD_EPSILON 0.001f // world units, radians and scale; how far a stored float may lie from the expected one
#define TD_DRAWS 64       // placements of each object the rules test draws: enough to reach every variation

/* An edition's fixture: its map, the strings' suffix letter and what XFix and the water give a placement there. */
typedef struct {
    cstring_t expansion, map, saved;
    char letter;                /* the suffix of every fixture string: R or X */
    float fix_scale, fix_angle; /* XFix's defScale and fixedRot in degrees */
    uint32_t fix_cells[4];      /* XFix's pathing texture at TD_FIX, x0 y0 x1 y1 in cells: turned in TFT */
    float bar_angle;            /* XBar's fixedRot in degrees */
    float surface;              /* the water's surface over the ground, by the tileset's Water.slk height */
    uint32_t version, drops;    /* war3map.doo's version and a new placement's dropTable */
} tdEdition_t;

static tdEdition_t const td_editions[] = {
    { "0", TE_PATHING, "Maps\\Doc\\Placed.w3m", 'R', 1.3f, 90, { 8, 18, 9, 23 }, 270, 60, 7, 0 },
    { "1", TE_PATHING_TFT, "Maps\\Doc\\Placed.w3x", 'X', 1.4f, 180, { 6, 20, 11, 21 }, 0, 28, 8, W3_NO_DROPS },
};

static float const td_fix[2] = { -200, 150 }; /* XFix's click: on the grid at -224, 160, a quarter up the cliff */

static tdEdition_t const *td_e; /* the edition a step runs in */

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TD_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = td_e->letter;
    return s;
}

/* The palette's objects of the open map by name, '|' between them. */
static cstring_t TD_Listed(void) {
    static char out[512];
    out[0] = '\0';
    FOR_EACH_ARRAY(uint32_t, i, edd.listed)
        snprintf(out + strlen(out), sizeof(out) - strlen(out), "%s%s", out[0] ? "|" : "", edd.objects[*i].name);
    return out;
}

static dooFile_t const *TD_Doo(void) { return ed.doc.place[LAYER_DOODADS]; }

/* Choose the object of id, as a click on its name in the palette does. */
static bool TD_Choose(cstring_t id) {
    edd.object = -1;
    FOR_LOOP(i, ARRAY_COUNT(edd.objects)) if (edd.objects[i].row->id == FS_SLKKey(id)) edd.object = (int32_t)i;
    return edd.object >= 0;
}

/* Where an object of id goes in the open map, as the palette builds it. */
static w3Site_t TD_Site(uint32_t id) {
    w3Site_t s = { .w3e = ed.doc.w3e, .version = TD_Doo()->version };
    s.water = W3_TilesetWater(Ed_PathTables(), ed.doc.w3e->tileset, NULL);
    s.foot = W3_PathTexture(Ed_PathTables(), id);
    FOR_EACH_ARRAY(edObject_t, o, edd.objects) if (o->row->id == id) s.row = o->row, s.table = o->table;
    return s;
}

static dooDoodad_t const *TD_Rec(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }
static uint32_t TD_Count(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }
static uint32_t TD_AllRebuilt(void) {
    return TE_Rebuilt((uint32_t[]){ 0, 0, ed.doc.wpm->width - 1, ed.doc.wpm->height - 1 });
}

static bool TD_Near(float a, float b) { return fabsf(a - b) <= TD_EPSILON; }

/* Two placements alike in what war3map.doo keeps of a new one. */
static bool TD_Same(dooDoodad_t const *a, dooDoodad_t const *b) {
    return a->id == b->id && a->variation == b->variation && !memcmp(a->pos, b->pos, sizeof(a->pos)) &&
           a->angle == b->angle && !memcmp(a->scale, b->scale, sizeof(a->scale)) && a->flags == b->flags &&
           a->life == b->life && a->dropTable == b->dropTable && a->editorId == b->editorId;
}

/* The section's keys and values come in file order, in one block the caller frees; none for a section not there. */
TEST(editor, ini_keys_list_a_section_in_file_order) {
    stbIniCache_t ini = { 0 };
    stbIniPair_t *out = NULL;
    T_ASSERT(Stb_IniCacheLoadBuffer(&ini, "[A]\nz=1\nb=WESTRING_B,Icon\\B\nq=3\n[B]\nx=4\n"));
    T_EQ(Stb_IniCacheKeys(&ini, "A", &out), 3u);
    T_NOT_NULL(out);
    if (out) {
        T_ASSERT(!strcmp(out[0].key, "z") && !strcmp(out[0].value, "1"));
        T_ASSERT(!strcmp(out[1].key, "b") && !strcmp(out[1].value, "WESTRING_B,Icon\\B"));
        T_ASSERT(!strcmp(out[2].key, "q") && !strcmp(out[2].value, "3"));
    }
    free(out);
    T_EQ(Stb_IniCacheKeys(&ini, "B", &out), 1u);
    T_ASSERT(out && !strcmp(out[0].key, "x"));
    free(out);
    T_EQ(Stb_IniCacheKeys(&ini, "C", &out), 0u);
    T_ASSERT(out == NULL);
    Stb_IniCacheFree(&ini);
}

/* The categories are [DoodadCategories] then [DestructibleCategories] in file order with their strings and icons, a
 * key that is no letter left out; the objects are those of the map's tileset (or "*"), The Frozen Throne's only in its
 * maps, by name, a destructable's EditorSuffix after its name. */
TEST(editor, doodad_palette_follows_the_edition_and_map) {
    static struct {
        cstring_t expansion, map, cats, icon, listed;
    } const cases[] = {
        { "0", TE_PATHING, "Q Steinbruch-R|K Seetang-R|T Holz-R|", "TestDoodQ-R",
          "Blume-R|Brücke-R (lang-R)|Fass-R|Mauer-R|Pfosten-R" },
        { "1", TE_PATHING, "K Seetang-X|Q Steinbruch-X|T Holz-X|B Brücken-X|", "TestDoodK-X",
          "Blume-X|Brücke-X (lang-X)|Fass-X|Mauer-X|Pfosten-X" },
        { "1", TE_PATHING_TFT, "K Seetang-X|Q Steinbruch-X|T Holz-X|B Brücken-X|", "TestDoodK-X",
          "Blume-X|Brücke-X (lang-X)|Fass-X|Frost-X|Mauer-X|Pfosten-X" },
    };
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(c, sizeof(cases) / sizeof(*cases)) {
        char cats[256] = "";
        Cvar_Set("fs_expansion", cases[c].expansion);
        T_ASSERT(ex.Init(cases[c].map));
        FOR_LOOP(i, edd.num_cats) {
            edCategory_t const *k = &edd.cats[i];
            T_EQ(k->table, k->b.value == 'T' || k->b.value == 'B' ? W3_PLACE_DESTRUCTS : W3_PLACE_DOODADS);
            snprintf(cats + strlen(cats), sizeof(cats) - strlen(cats), "%c %s|", k->b.value, k->b.text);
        }
        T_STREQ(cats, cases[c].cats);
        T_ASSERT(edd.num_cats && strstr(edd.cats[0].b.icon, cases[c].icon) && edd.cats[0].b.gl);
        T_STREQ(TD_Listed(), cases[c].listed);
        T_EQ(edd.object, -1);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* A placement takes World Editor's defaults: XFix its fixed facing and scale, its 2 by 6 texture's corner on the grid
 * (turned a quarter in TFT) and the ground under it; XNon, which floats and has no texture, where it is clicked, on the
 * water surface or the cliff; XBar a destructable's life. Each is one edit with the next creation number that rebuilds
 * the pathing under its texture; undo and redo take them back and put them again, and the saved map holds them. */
TEST(editor, a_placement_takes_world_editors_defaults) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, sizeof(td_editions) / sizeof(*td_editions)) {
        tdEdition_t const *ed_e = &td_editions[e];
        uint32_t const *c = ed_e->fix_cells, cells = (c[2] - c[0] + 1) * (c[3] - c[1] + 1);
        float const water[2] = { TE_V(6) + 10, TE_V(6) + 20 }, cliff[2] = { TE_V(2), TE_V(6) };
        dooDoodad_t placed[4];
        Cvar_Set("fs_expansion", ed_e->expansion);
        T_ASSERT(ex.Init(ed_e->map));
        T_EQ(TD_Count(), 5u);
        T_EQ(TD_Doo()->version, ed_e->version);

        T_ASSERT(TD_Choose("XFix") && Ed_PlaceAt(td_fix[0], td_fix[1]));
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_PLACE && cmd->layer == LAYER_DOODADS && cmd->path.count == 1);
        T_EQ(TD_Count(), 6u);
        dooDoodad_t const *d = TD_Rec(5);
        T_ASSERT(d->id == FS_SLKKey("XFix") && d->variation == 0 && d->editorId == 5);
        T_ASSERT(d->pos[0] == -224 && d->pos[1] == 160 && TD_Near(d->pos[2], 24)); /* a quarter of 128 up */
        T_ASSERT(TD_Near(d->angle, (float)DEG2RAD(ed_e->fix_angle)));
        T_ASSERT(d->scale[0] == ed_e->fix_scale && d->scale[1] == ed_e->fix_scale && d->scale[2] == ed_e->fix_scale);
        T_ASSERT(d->flags == W3_PLACE_FLAGS && d->life == W3_PLACE_NO_LIFE && d->dropTable == ed_e->drops);
        T_EQ(TE_Rebuilt(c), cells);
        T_EQ(TD_AllRebuilt(), cells);
        placed[0] = *d;

        T_ASSERT(TD_Choose("XNon") && Ed_PlaceAt(water[0], water[1]));
        cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_PLACE && cmd->path.count == 0); /* no pathing texture */
        d = TD_Rec(6);
        T_ASSERT(d->pos[0] == water[0] && d->pos[1] == water[1] && TD_Near(d->pos[2], ed_e->surface));
        T_ASSERT(d->editorId == 6 && d->variation < TD_Site(d->id).row->numVar);
        T_ASSERT(d->scale[0] >= 0.5f && d->scale[0] <= 0.6f); /* XNon's range in both editions */
        T_ASSERT(d->scale[1] == d->scale[0] && d->scale[2] == d->scale[0]);
        placed[1] = *d;
        T_ASSERT(Ed_PlaceAt(cliff[0], cliff[1]));
        T_ASSERT(TD_Near(TD_Rec(7)->pos[2], 128) && TD_Rec(7)->editorId == 7); /* dry: on the ground, a layer up */
        placed[2] = *TD_Rec(7);

        T_ASSERT(TD_Choose("XBar") && Ed_PlaceAt(-400, -200));
        d = TD_Rec(8);
        T_ASSERT(d->life == W3_PLACE_LIFE && d->editorId == 8 && TD_Near(d->angle, (float)DEG2RAD(ed_e->bar_angle)));
        T_EQ(TD_AllRebuilt(), cells); /* a destructable that is no bridge stamps nothing */
        placed[3] = *d;
        FOR_LOOP(i, 4) {
            w3Site_t const s = TD_Site(placed[i].id);
            T_EQ(W3_PlaceCheck(&s, &placed[i]), 0u);
        }
        T_EQ(ed.doc.count, 4u);

        FOR_LOOP(i, 4) Ed_Undo();
        T_EQ(TD_Count(), 5u);
        T_EQ(TD_AllRebuilt(), 0u);
        FOR_LOOP(i, 4) Ed_Redo();
        T_EQ(TD_Count(), 9u);
        FOR_LOOP(i, 4) T_ASSERT(TD_Same(TD_Rec(5 + i), &placed[i]));
        T_EQ(TD_AllRebuilt(), cells);

        TE_RemoveSaved(ed_e->saved);
        T_ASSERT(Ed_SaveAs(ed_e->saved));
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved(ed_e->saved, &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *doo = W3Map_Find(&doc, "war3map.doo");
            T_ASSERT(doo && doo->data);
            if (doo && doo->data) {
                dooFile_t const *file = doo->data;
                T_EQ(file->version, ed_e->version);
                T_EQ(ARRAY_COUNT(file->doodads), 9u);
                FOR_LOOP(i, ARRAY_COUNT(file->doodads) == 9 ? 4 : 0)
                    T_ASSERT(TD_Same(&file->doodads[5 + i], &placed[i]));
            }
            W3Map_Free(&doc);
        }
        free(saved);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* Every object of both palettes placed anywhere keeps every rule maptool -doodads checks the retail maps by, with each
 * variation and scales across the range; a placement changed as the maps' makers changed theirs breaks its rule. */
TEST(editor, new_placements_keep_every_rule) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, sizeof(td_editions) / sizeof(*td_editions)) {
        Cvar_Set("fs_expansion", td_editions[e].expansion);
        T_ASSERT(ex.Init(td_editions[e].map));
        FOR_EACH_ARRAY(uint32_t, i, edd.listed) {
            w3Site_t const s = TD_Site(edd.objects[*i].row->id);
            uint32_t seed = 12345 + *i, at = 777, seen = 0;
            float lo = s.row->maxScale, hi = s.row->minScale, turn[2] = { 7, -1 };
            FOR_LOOP(k, TD_DRAWS) {
                float const pos[2] = { -480.0f + (float)(W3_Rand(&at) % 960), -480.0f + (float)(W3_Rand(&at) % 960) };
                dooDoodad_t const d = W3_NewPlacement(&s, pos, &seed);
                T_EQ(W3_PlaceCheck(&s, &d), 0u);
                seen |= 1u << d.variation, lo = MIN(lo, d.scale[0]), hi = MAX(hi, d.scale[0]);
                turn[0] = MIN(turn[0], d.angle), turn[1] = MAX(turn[1], d.angle);
            }
            T_EQ(seen, (1u << MAX(s.row->numVar, 1u)) - 1);
            if (s.row->randScale) T_ASSERT(hi - lo >= 0.75f * (s.row->maxScale - s.row->minScale));
            if (s.row->fixedRot < 0) T_ASSERT(turn[1] - turn[0] > (float)M_PI);
        }

        w3Site_t const s = TD_Site(FS_SLKKey("XTst"));
        uint32_t seed = 99;
        dooDoodad_t const d = W3_NewPlacement(&s, (float[]){ 0, -300 }, &seed);
        dooDoodad_t x[W3_RULE_COUNT];
        T_EQ(W3_PlaceCheck(&s, &d), 0u);
        FOR_LOOP(r, W3_RULE_COUNT) x[r] = d;
        x[W3_RULE_FLAGS].flags = 3; /* the maps' most common edit */
        x[W3_RULE_VARIATION].variation = s.row->numVar;
        x[W3_RULE_SCALE].scale[2] += 0.1f;
        x[W3_RULE_GRID].pos[0] += 16;
        x[W3_RULE_Z].pos[2] += 5;
        x[W3_RULE_LIFE].life = 40;
        x[W3_RULE_FACING].angle = -0.5f;
        x[W3_RULE_DROPS].dropTable = 0;
        FOR_LOOP(r, W3_RULE_COUNT) T_EQ(W3_PlaceCheck(&s, &x[r]), r == W3_RULE_DROPS && s.version < 8 ? 0u : 1u << r);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* By mouse: the Layer menu brings the Doodad palette; its drop-down chooses the destructables' category and a click on
 * the bridge's name chooses it; over the map an outline shows where it would go, and a click places it there with
 * its pathing; the Edit menu takes it back; Escape puts it down; redone, it is selected, dragged and deleted as any
 * placement; the Layer menu brings the terrain palette back. */
static void TD_StepPlace(void) {
    struct nk_vec2 p;
    float x, y;
    edList_t const *list = ed.doc.open ? Ed_List(LAYER_DOODADS) : NULL;
    uint32_t const count = list ? ARRAY_COUNT(list->recs) : 0;
    switch (te.stage) {
    case 0: if (list && TE_Click(TD_S("Ebene-?"))) te.stage++; break;
    case 1: if (TE_Click(TD_S("Doodads-?"))) te.stage++; break;
    case 2: { /* the default category: Seetang's flower in RoC, Holz's barrel and bridge in TFT */
        cstring_t const first = td_e->letter == 'R' ? "Seetang-?" : "Holz-?";
        if (!TE_Find(TD_S("Doodad-Palette-?")) || !TE_Find(TD_S(first))) break;
        T_EQ(edd.palette, PALETTE_DOODADS);
        T_ASSERT(TE_Icon(TD_S(td_e->letter == 'R' ? "TestDoodK-?" : "TestDestT-?"), &x, &y) > 0);
        T_ASSERT((TE_Find(TD_S("Blume-?")) != NULL) == (td_e->letter == 'R'));
        T_ASSERT((TE_Find(TD_S("Fass-?")) != NULL) == (td_e->letter == 'X'));
        T_ASSERT(!TE_Find(TD_S("Mauer-?")) && !TE_Find("Frost-X"));
        if (TE_Click(TD_S(first))) te.stage++;
        break;
    }
    case 3: if (TE_Click(TD_S("Holz-?"))) te.stage++; break;
    case 4:
        if (!TE_Find(TD_S("Fass-?"))) break;
        T_EQ(edd.cat, 2u);
        T_ASSERT(TE_Icon(TD_S("TestDestT-?"), &x, &y) > 0 && !TE_Find(TD_S("Mauer-?")) && !TE_Find(TD_S("Blume-?")));
        if (TE_Click(TD_S("Brücke-? (lang-?)"))) te.stage++;
        break;
    case 5:
        if (edd.object < 0 || !Ed_Project(-400, 0, 0, &p)) break;
        T_EQ(edd.objects[edd.object].row->id, FS_SLKKey("XBrg"));
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 6: /* the outline on the grid where the bridge's 4 by 4 texture puts it */
        if (!Ed_Project(-384, 0, 0, &p)) break;
        FOR_LOOP(i, te.num_outlines) {
            struct nk_rect const *r = &te.outlines[i];
            if (fabsf(r->x + r->w / 2 - p.x) > TE_SLOP || fabsf(r->y + r->h / 2 - p.y) > TE_SLOP) continue;
            TE_Down(te.mx, te.my), te.release = true, te.stage++;
            break;
        }
        break;
    case 7:
        if (count != 6) break;
        T_ASSERT(TD_Rec(5)->id == FS_SLKKey("XBrg") && TD_Rec(5)->pos[0] == -384 && TD_Rec(5)->pos[1] == 0);
        T_ASSERT(TD_Rec(5)->editorId == 5 && TD_Rec(5)->life == W3_PLACE_LIFE && TD_Rec(5)->dropTable == td_e->drops);
        T_EQ(TE_Rebuilt((uint32_t[]){ 2, 14, 5, 17 }), 16u); /* the bridge's cells */
        T_EQ(TD_AllRebuilt(), 16u);
        T_EQ(ed.doc.count, 1u);
        T_ASSERT(edd.object >= 0); /* still chosen: the next click places another */
        if (TE_Click(TD_S("Bearbeiten-?"))) te.stage++;
        break;
    case 8:
        T_ASSERT(TE_Shown(LAYER_DOODADS, 5));
        if (TE_Click(TD_S("Rückgängig-?: Doodads hinzufügen-?"))) te.stage++;
        break;
    case 9:
        if (count != 5) break;
        T_EQ(TD_AllRebuilt(), 0u);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 10:
        T_EQ(edd.object, -1);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 11:
        if (count != 6 || !Ed_Project(TD_Rec(5)->pos[0], TD_Rec(5)->pos[1], 0, &p)) break;
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 12:
        T_EQ(ed.drag, DRAG_MOVE);
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == 5);
        TE_Move(te.mx + 40, te.my + 20), te.stage++;
        break;
    case 13: TE_Up(), te.stage++; break;
    case 14:
        T_EQ(ed.doc.count, 2u); /* the placement and the move */
        T_ASSERT(TD_Rec(5)->pos[0] != -384);
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 15:
        if (count != 5) break;
        T_EQ(ed.doc.count, 3u);
        if (TE_Click(TD_S("Ebene-?"))) te.stage++;
        break;
    case 16: if (TE_Click(TD_S("Gelände-?"))) te.stage++; break;
    case 17:
        if (!TE_Find(TD_S("Gelände-Palette-?"))) break;
        T_ASSERT(!TE_Find(TD_S("Doodad-Palette-?")));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 18: if (TE_Click(TD_S("Nein-?"))) te.stage++; break; /* the edits are still there: quit without saving */
    }
}

TEST(editor, places_doodads_by_mouse_from_the_palette) {
    FOR_LOOP(e, sizeof(td_editions) / sizeof(*td_editions)) {
        td_e = &td_editions[e];
        TE_Begin(TD_StepPlace);
        Cvar_Set("fs_expansion", td_e->expansion);
        TE_Run(td_e->map);
        T_EQ(te.stage, 19u);
    }
    Cvar_Set("fs_expansion", "0");
}
