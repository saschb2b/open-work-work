/*
 * test_editor_models.c - the placements drawn as their models and the shadows redrawn after an edit
 * (games/warcraft-3/editor/ed_models.c, games/warcraft-3/common/w3_models.c, docs/editor/models.md),
 * with test_editor.h's hand, on the pathing maps Maps\Editor\Pathing.w3m and .w3x (test_editor_pathing.c describes
 * them): doodads XTst (Wall0.mdx), XBrg (Bridge.mdx), XBar and XNon (no model in the data), Zzzz (no table row), each
 * at z 0 facing 270 degrees at scale 1; and the codec units Hpal (player 0, colour 2), hfoo (0), nfod (12, no model),
 * nmrl (12, a row without a model), ngol (15) and sloc (1). Reign of Chaos' map numbers its neutrals 12 to 15, shown in
 * the 1.29 neutral colours 24 to 27; The Frozen Throne's was saved by editor 6072, so its neutrals are 24 to 27
 * (W3_NeutralSlot) and slots 12 and 15 are players 13 and 16: nfod and nmrl show colour 12, ngol 15.
 * The fixture tables (resources-src/EditorData) differ per edition and from retail:
 *   - UnitUI.slk: Hpal modelScale 1.25, scale 1.5, customTeamColor, tint 255/200/150 (TFT 1.4, 1.6, teamColor 7);
 *     hfoo 0.9, teamColor 4 (TFT 1.05, tint 120/255/255); ngol 0.75 (TFT 0.85), its teamColor left out; nmrl has
 *     only test_editor_minimap.c's nbmmIcon;
 *   - DestructableData.slk: XBrg's texFile Plank and selcircsize 180 (TFT PlankX, 220);
 *   - [WorldEditArt]: Objects\Test's models as .mdl, the TFT InvalidObject one the data lacks; [WorldEditMisc]
 *     RandomUnitScale 2.25 and RandomBuildingScale 4.5 (TFT 3.0, 6.0).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_models.h"

#define TM_EPSILON 0.001f // world units, radians and scale; how far a float may lie from the expected one

/* What one placement shows in an edition: its model (empty: a marker), scale, team colour, tint and selection
 * radius. */
typedef struct {
    cstring_t model;
    float scale;
    uint32_t team;
    color32_t tint; /* alpha 0: untinted */
    float radius;
} tmShown_t;

/* An edition's fixture and what its placements show. */
typedef struct {
    cstring_t expansion, map, plank;
    tmShown_t doodads[5], units[6];
} tmEdition_t;

#define TM_INVALID "Objects\\Test\\InvalidModel.mdl"
#define TM_UNLISTED "Objects\\Test\\InvalidObject.mdl"
#define TM_START "Objects\\Test\\StartLocation.mdl"

#define TM_HOSTILE PLAYER_NEUTRAL_AGGRESSIVE /* a classic map's slot 12, in TeamColor24 as 1.29's data colours it */
#define TM_PASSIVE PLAYER_NEUTRAL_PASSIVE

static tmEdition_t const tm_editions[] = {
    { "0", TE_PATHING, "ReplaceableTextures\\Test\\Plank",
      { { "Doodads\\Test\\Wall0.mdx", 1, TM_PASSIVE, { 0 }, 50 },
        { "Doodads\\Test\\Bridge.mdx", 1, TM_PASSIVE, { 0 }, 90 },
        { TM_INVALID, 1, TM_PASSIVE, { 0 }, 50 }, { TM_UNLISTED, 1, TM_PASSIVE, { 0 }, 50 },
        { TM_INVALID, 1, TM_PASSIVE, { 0 }, 50 } },
      { { "Units\\Test\\Paladin.mdx", 1.25f, 2, { 255, 200, 150, 255 }, 54 },
        { "Units\\Test\\Footman.mdx", 0.9f, 4, { 0 }, 36 }, { TM_INVALID, 1, TM_HOSTILE, { 0 }, 43.2f },
        { TM_INVALID, 1, TM_HOSTILE, { 0 }, 0 }, { "Units\\Test\\GoldMine.mdx", 0.75f, TM_PASSIVE, { 0 }, 108 },
        { TM_START, 1, 1, { 0 }, 50 } } },
    { "1", TE_PATHING_TFT, "ReplaceableTextures\\Test\\PlankX",
      { { "Doodads\\Test\\Wall0.mdx", 1, TM_PASSIVE, { 0 }, 50 },
        { "Doodads\\Test\\Bridge.mdx", 1, TM_PASSIVE, { 190, 245, 160, 255 }, 110 },
        { TM_INVALID, 1, TM_PASSIVE, { 0 }, 50 }, { "", 0, 0, { 0 }, 0 }, { TM_INVALID, 1, TM_PASSIVE, { 0 }, 50 } },
      { { "Units\\Test\\Paladin.mdx", 1.4f, 7, { 0 }, 57.6f },
        { "Units\\Test\\Footman.mdx", 1.05f, 0, { 120, 255, 255, 255 }, 36 }, { TM_INVALID, 1, 12, { 0 }, 43.2f },
        { TM_INVALID, 1, 12, { 0 }, 0 }, { "Units\\Test\\GoldMine.mdx", 0.85f, 15, { 0 }, 108 },
        { TM_START, 1, 1, { 0 }, 50 } } },
};

static tmEdition_t const *tm_e; /* the edition a step runs in */

/* One placement as the last frame showed it: its model's name, transform, colour, tint and the stand sequence; a
 * marker where the edition has none. */
static void TM_Check(edLayer_t layer, uint32_t index, tmShown_t const *want) {
    renderEntity_t const *e = TE_Entity(layer, index);
    float const *pos = Ed_Pos(layer, index);
    if (!want->model[0]) {
        T_NULL(e);
        T_ASSERT(TE_Marker(layer, index) > 0);
        return;
    }
    T_NOT_NULL(e);
    if (!e) return;
    T_ASSERT(TE_Marker(layer, index) == 0);
    T_STREQ(TE_ModelName(e->model), want->model);
    T_FEQ(e->origin.z, pos[2], TM_EPSILON);
    T_FEQ(e->angle, layer == LAYER_DOODADS ? 1.5f * (float)M_PI : 1.57f, TM_EPSILON);
    T_FEQ(e->scale, want->scale, TM_EPSILON);
    T_FEQ(e->radius, want->radius, TM_EPSILON);
    T_EQ(e->team, want->team);
    T_EQ(e->frame, (uint32_t)TE_STAND);
    T_EQ(e->tint_valid, want->tint.a != 0);
    if (want->tint.a) T_ASSERT(!memcmp(&e->tint, &want->tint, sizeof(e->tint)));
    T_ASSERT(e->number > 0 && !(e->flags & RF_SELECTED));
}

/* The first frame: every placement as the edition shows it; XBrg's plank texture; Barrel's and Flower's models tried
 * and let go. The second: nothing loads again. Then Hpal is picked by its model and selected. */
static void TM_StepShows(void) {
    static uint32_t loads;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.num_ents) break;
        FOR_LOOP(i, 5) TM_Check(LAYER_DOODADS, i, &tm_e->doodads[i]);
        FOR_LOOP(i, 6) TM_Check(LAYER_UNITS, i, &tm_e->units[i]);
        renderEntity_t const *bridge = TE_Entity(LAYER_DOODADS, 1);
        T_ASSERT(bridge && bridge->skin == re.LoadTexture(tm_e->plank));
        T_ASSERT(TE_Entity(LAYER_DOODADS, 0) && !TE_Entity(LAYER_DOODADS, 0)->skin);
        loads = 0;
        FOR_LOOP(i, te.num_models) {
            loads += te.loads[i];
            T_EQ(te.refs[i], te.loadable[i] ? te.loads[i] : 0u); /* an empty model is let go at once */
            T_ASSERT(te.loads[i] == 1 || !strncmp(te.models[i], "Objects\\Test\\", 13)); /* World Editor's: per type */
        }
        te.stage++;
        break;
    case 1: {
        uint32_t now = 0;
        FOR_LOOP(i, te.num_models) now += te.loads[i];
        T_EQ(now, loads); /* each type's model loaded once */
        float const *pos = Ed_Pos(LAYER_UNITS, 0);
        struct nk_vec2 p;
        T_ASSERT(Ed_Project(pos[0], pos[1], pos[2], &p));
        TE_Down(p.x, p.y), te.stage++;
        break;
    }
    case 2:
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == 0);
        T_ASSERT(TE_Selected(LAYER_UNITS, 0) && !TE_Selected(LAYER_UNITS, 1));
        TE_Up(), te.stage++;
        break;
    case 3: TE_Close(), te.stage++; break;
    }
}

TEST(editor, draws_placements_as_their_models) {
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tm_e = &tm_editions[e];
        TE_Begin(TM_StepShows);
        Cvar_Set("fs_expansion", tm_e->expansion);
        TE_Run(tm_e->map);
        T_EQ(te.stage, 4u);
        FOR_LOOP(i, te.num_models) T_EQ(te.refs[i], 0u); /* the map closed: every model let go */
    }
    Cvar_Set("fs_expansion", "0");
}

/* With an object of the Doodad palette chosen the pointer shows its model where a click would place it, after the
 * placements, unnumbered so picking passes it by; with none chosen it is gone. */
static void TM_StepPreview(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        FOR_LOOP(i, ARRAY_COUNT(edd.objects)) if (edd.objects[i].row->id == MAKEFOURCC('X', 'T', 's', 't'))
            edd.object = (int32_t)i;
        T_ASSERT(edd.object >= 0);
        TE_Move(TE_WINDOW_W / 2, TE_WINDOW_H / 2), te.stage++;
        break;
    case 1: {
        dooDoodad_t d;
        T_ASSERT(Ed_Placing(&d));
        T_EQ(te.num_ents, 5u + 6u + 1u);
        renderEntity_t const *last = &te.ents[te.num_ents - 1];
        /* XTst's variation 1 has no model in the data, nor has its base model: World Editor's InvalidModel stands in */
        T_STREQ(TE_ModelName(last->model), d.variation ? TM_INVALID : "Doodads\\Test\\Wall0.mdx");
        T_EQ(last->number, 0u);
        T_FEQ(last->origin.x, d.pos[0], TM_EPSILON);
        T_FEQ(last->origin.y, d.pos[1], TM_EPSILON);
        T_FEQ(last->angle, d.angle, TM_EPSILON);
        T_FEQ(last->scale, d.scale[0], TM_EPSILON);
        edd.object = -1, te.stage++;
        break;
    }
    case 2:
        T_EQ(te.num_ents, 5u + 6u);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, previews_the_chosen_object_as_its_model) {
    TE_Begin(TM_StepPreview);
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 3u);
}

/* Every edit that bakes shadows hands the renderer war3map.shd's cells as they then are: a doodad's move, its undo and
 * redo, a height stroke; an edit that changes none (a unit's move) hands nothing. The terrain goes its own way. */
TEST(editor, redraws_the_shadows_after_each_edit) {
    static cstring_t const editions[] = { "0", "1" };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", editions[e]);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(TE_PATHING));
        T_ASSERT(ed.doc.open && ed.doc.shd);
        if (!ed.doc.shd) {
            ex.Shutdown();
            continue;
        }
        uint32_t const n = ARRAY_COUNT(ed.doc.shd->bytes);
        T_EQ(te.shades, 0u); /* opening draws the map's own */
        float const from[2] = { 0, -64 }, to[2] = { -128, -64 }, ufrom[2] = { -500, 300 }, uto[2] = { -400, 300 };
        Ed_Move(LAYER_DOODADS, 0, from, to);
        T_EQ(te.shades, 1u);
        T_ASSERT(ARRAY_COUNT(te.shade) == n && !memcmp(te.shade, ed.doc.shd->bytes, n));
        Ed_Undo();
        T_EQ(te.shades, 2u);
        T_ASSERT(ARRAY_COUNT(te.shade) == n && !memcmp(te.shade, ed.doc.shd->bytes, n));
        Ed_Redo();
        T_EQ(te.shades, 3u);
        T_ASSERT(!memcmp(te.shade, ed.doc.shd->bytes, n));
        Ed_Move(LAYER_UNITS, 0, ufrom, uto);
        T_EQ(te.shades, 3u);
        uint32_t const terrain = te.updates;
        TE_Stroke(TE_V(7), TE_V(7));
        T_EQ(te.shades, 4u);
        T_ASSERT(!memcmp(te.shade, ed.doc.shd->bytes, n));
        T_ASSERT(te.updates > terrain && !strcmp(te.update_name, "war3map.w3e"));
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

static bool tmo_versions(cstring_t path) { return strstr(path, "Wall_V") == NULL && strstr(path, "_V") != NULL; }

/* The data-only rules the game and the editor share. */
TEST(editor, model_rules_follow_the_game) {
    PATHSTR out;
    w3ObjectModel_t const roc = { "Doodads\\Test", "Wall", 2, 5 }, full = { "x", "Doodads\\Test\\Wall.mdl", 1, 0 };
    T_ASSERT(W3_ObjectModel(&roc, NULL, out, sizeof(out)));
    T_STREQ(out, "Doodads\\Test\\Wall\\Wall1.mdx"); /* dir\file\file, the variation at most numVar - 1 */
    T_ASSERT(W3_ObjectModel(&full, NULL, out, sizeof(out)));
    T_STREQ(out, "Doodads\\Test\\Wall.mdx");
    w3UnitModel_t unit = { MAKEFOURCC('h', 'p', 'x', 'e'), "Units\\Human\\Phoenix\\Phoenix", 0, 1 };
    W3_UnitModel(&unit, NULL, out, sizeof(out));
    T_STREQ(out, "Units\\Human\\Phoenix\\PhoenixEgg.mdx");
    unit.file = "Units\\Test\\Egg.mdl";
    W3_UnitModel(&unit, NULL, out, sizeof(out));
    T_STREQ(out, "Units\\Test\\Egg.mdl");
    /* 1.29.2: the edition's own model where the type's versions and the data have one, else the file itself */
    w3UnitModel_t own = { MAKEFOURCC('h', 'm', 'p', 'r'), "Units\\Test\\Priest.mdl", 2, 1 };
    W3_UnitModel(&own, tmo_versions, out, sizeof(out));
    T_STREQ(out, "Units\\Test\\Priest_V1.mdx");
    own.edition = 0;
    W3_UnitModel(&own, tmo_versions, out, sizeof(out));
    T_STREQ(out, "Units\\Test\\Priest.mdl");
    own.versions = 1;
    W3_UnitModel(&own, tmo_versions, out, sizeof(out));
    T_STREQ(out, "Units\\Test\\Priest_V0.mdx");
    own = (w3UnitModel_t){ own.id, "Units\\Test\\Wall", 3, 1 };
    W3_UnitModel(&own, tmo_versions, out, sizeof(out));
    T_STREQ(out, "Units\\Test\\Wall.mdx");
    T_EQ(W3_UnitColor(-1, true, 5, 3), 5u);  /* the placement's, where customTeamColor allows */
    T_EQ(W3_UnitColor(-1, true, -1, 3), 3u); /* none placed: the owner's */
    T_EQ(W3_UnitColor(6, false, 5, 3), 6u);  /* the type's own */
    T_EQ(W3_UnitColor(0, false, 5, 3), 3u);  /* a teamColor left out reads 0: the owner's */
    T_EQ(W3_UnitColor(0, true, -1, 3), 0u);  /* 0 with customTeamColor: red */
    uint32_t number;
    T_ASSERT(W3_SlotPlayer(13, MAP_CLASSIC_PLAYER_SLOTS, &number) && number == PLAYER_NEUTRAL_VICTIM);
    T_ASSERT(W3_SlotPlayer(25, MAP_CLASSIC_PLAYER_SLOTS, &number) && number == PLAYER_NEUTRAL_VICTIM);
    T_ASSERT(!W3_SlotPlayer(17, MAP_CLASSIC_PLAYER_SLOTS, &number));
    T_ASSERT(W3_SlotPlayer(25, MAP_WIDE_PLAYER_SLOTS, &number) && number == PLAYER_NEUTRAL_VICTIM);
    T_ASSERT(W3_SlotPlayer(13, MAP_WIDE_PLAYER_SLOTS, &number) && number == 13);
    T_ASSERT(!W3_SlotPlayer(28, MAP_WIDE_PLAYER_SLOTS, &number));
    T_FEQ(W3_SelectionRadius(W3_MODEL_UNITS, 2, 0), W3_SEL_SCALE, TM_EPSILON);
    T_FEQ(W3_SelectionRadius(W3_MODEL_DESTRUCTS, 0, 30), 30, TM_EPSILON);
    T_FEQ(W3_SelectionRadius(W3_MODEL_DESTRUCTS, 0, 0), W3_SEL_DEFAULT, TM_EPSILON);
}

/* A map's object data: a custom unit takes its base's row and the model its umdl names; a changed standard unit
 * without one keeps its row's; its uver says which editions have a model of their own; an id neither the data nor a table knows has none. An item of war3mapUnits.doo (iXpm) is
 * found in ItemData.slk after UnitUI.slk, with its scale, selection size and file (Reign of Chaos's fixture). */
TEST(editor, custom_objects_take_their_base_model) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    w3ModelTables_t t = { .path = Ed_PathTables() };
    T_ASSERT(W3_LoadModelTables(&t));
    objMod_t mods[] = { { .id = MAKEFOURCC('u', 'm', 'd', 'l'), .type = OBJ_STRING, .value.s = "Units\\Test\\Footman" },
                        { .id = MAKEFOURCC('u', 'h', 'p', 'm'), .type = OBJ_INT, .value.i = 500 },
                        { .id = MAKEFOURCC('u', 'v', 'e', 'r'), .type = OBJ_INT, .value.i = 2 } };
    objSet_t set = { 0 }, empty = { 0 };
    set.mods = mods, ARRAY_COUNT(set.mods) = 3;
    objRecord_t custom = { .base = MAKEFOURCC('H', 'p', 'a', 'l'), .id = MAKEFOURCC('H', '0', '0', '0') };
    objRecord_t changed = { .base = MAKEFOURCC('h', 'f', 'o', 'o') };
    custom.sets = &set, ARRAY_COUNT(custom.sets) = 1, changed.sets = &empty, ARRAY_COUNT(changed.sets) = 1;
    objFile_t w3u = { 0 };
    w3u.custom = &custom, ARRAY_COUNT(w3u.custom) = 1, w3u.original = &changed, ARRAY_COUNT(w3u.original) = 1;
    w3MapObjects_t const objs = { { [W3_MODEL_UNITS] = &w3u } };
    w3ModelTable_t table = W3_MODEL_TABLES;
    w3ModelRow_t own;
    char out[MAX_PATHLEN];
    w3ModelRow_t const *row = W3_MapModelRow(&t, &objs, true, custom.id, &table, &own);
    T_ASSERT(row && row->id == custom.base && table == W3_MODEL_UNITS);
    T_STREQ(own.file, "Units\\Test\\Footman");
    T_ASSERT(W3_RowModel(&own, table, &MAKE(w3ModelPick_t, 0, 1, tmo_versions), out, sizeof(out)));
    T_STREQ(out, "Units\\Test\\Footman_V1.mdx"); /* uver: the map's own model has one for The Frozen Throne */
    row = W3_MapModelRow(&t, &objs, true, changed.base, &table, &own);
    T_ASSERT(row && row->id == changed.base && own.file == row->file && own.versions == row->versions);
    T_NULL(W3_MapModelRow(&t, &objs, true, MAKEFOURCC('H', '0', '0', '1'), &table, &own));
    T_NULL(own.file);
    T_ASSERT(W3_MapModelRow(&t, &objs, false, MAKEFOURCC('X', 'B', 'r', 'g'), &table, &own) &&
             table == W3_MODEL_DESTRUCTS);
    row = W3_MapModelRow(&t, &objs, true, MAKEFOURCC('i', 'X', 'p', 'm'), &table, &own);
    T_ASSERT(row && table == W3_MODEL_ITEMS && own.file == row->file);
    if (row) {
        T_FEQ(row->scale, 1.75f, TM_EPSILON);
        T_FEQ(W3_SelectionRadius(table, row->sel, row->radius), 36, TM_EPSILON); /* not its selSize, 40 (#3068) */
        T_ASSERT(W3_RowModel(row, table, &MAKE(w3ModelPick_t, 0, 1), out, sizeof(out)));
        T_STREQ(out, "Objects\\Test\\Crown.mdx");
    }
    W3_FreeModelTables(&t);
    ex.Shutdown();
}
