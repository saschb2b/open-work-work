/*
 * ed_models.c - the placements of war3map.doo and war3mapUnits.doo drawn as their models, as World Editor 1.29.2
 * draws them (docs/editor/models.md). A placement's model is the one the game spawns it with
 * (w3_models.c): its table's file for its variation, through the map's object data, at its facing and scale, a unit in
 * its team colour and tint. A start location, a random unit or building, an id no table lists and a model that does
 * not load take World Editor's own models from [WorldEditArt] of UI\WorldEditData.txt; where even that fails a marker
 * stands in (ed_view.c), logged once for the type. Each type's model loads once, the first time the open map shows
 * it, and is released when the map closes.
 */
#include "ed_models.h"
#include "ed_clickhelp.h"
#include "ed_unit.h"
#include "ed_ghost.h"
#include "ed_select.h"
#include "ed_assetcheck.h"
#include "games/warcraft-3/common/asset_names.h"
#include "games/warcraft-3/common/w3_jassgen.h"
#include <stdlib.h>

#define ED_HASH_ID 0x9E3779B1u    // Fibonacci hashing's multiplier: spreads an id over the slots
#define ED_HASH_VAR 0x85EBCA6Bu   // a second odd multiplier, for the variation and layer

/* [WorldEditArt]'s keys for each art, and the [WorldEditMisc] key of its scale (NULL: the placement's). */
static struct {
    cstring_t model, scale;
} const ed_art_keys[ART_COUNT] = {
    [ART_START] = { "StartLocation", NULL },
    [ART_INVALID_OBJECT] = { "InvalidObject", NULL },
    [ART_INVALID_MODEL] = { "InvalidModel", NULL },
    [ART_RANDOM_UNIT] = { "RandomUnitModel", "RandomUnitScale" },
    [ART_RANDOM_BUILDING] = { "RandomUnitModel", "RandomBuildingScale" },
};

/* The map's object data files, by the table their records' base ids name (w3MapObjects_t). */
static cstring_t const ed_object_files[W3_MODEL_TABLES] = {
    [W3_MODEL_DOODADS] = "war3map.w3d",
    [W3_MODEL_DESTRUCTS] = "war3map.w3b",
    [W3_MODEL_UNITS] = "war3map.w3u",
    [W3_MODEL_ITEMS] = "war3map.w3t",
};

static struct {
    w3ModelTables_t tables;        /* the four tables, read through ed_path.c's reader at Ed_Init */
    PATHSTR art[ART_COUNT];        /* [WorldEditArt]'s models; empty where the file lacks one (logged) */
    float art_scale[ART_COUNT];    /* [WorldEditMisc]'s; 0: the placement's */
    model_t *terrain, *unit;       /* active map's day/night models, owned until a change of map or environment */
    uint8_t ground, light;         /* war3map.w3i's tileset and light override used to resolve the pair */
    edModel_t slots[ED_MODEL_SLOTS];
    uint32_t used;
    bool full;                     /* a type found no slot (logged once a map) */
    renderEntity_t *ents;          /* the frame's entities, which the view hands the renderer */
    edPick_t *picks;               /* the placement each entity is, by its number - 1 */
    uint32_t cap;
} edm;

/* World Editor's models and their scales, and the four tables; data is NULL when UI\WorldEditData.txt did not load. */
void Ed_LoadModels(stbIniCache_t const *data) {
    Ed_FreeModels();
    edm.tables = (w3ModelTables_t){ .path = Ed_PathTables() };
    W3_LoadModelTables(&edm.tables);
    Ed_LoadClickHelp(data);
    FOR_LOOP(i, ART_COUNT) {
        cstring_t const model = data ? Stb_IniCacheFind(data, "WorldEditArt", ed_art_keys[i].model) : NULL;
        cstring_t const scale = data && ed_art_keys[i].scale ? Stb_IniCacheFind(data, "WorldEditMisc",
                                                                                  ed_art_keys[i].scale) : NULL;
        snprintf(edm.art[i], sizeof(edm.art[i]), "%s", model ? model : "");
        edm.art_scale[i] = scale ? (float)atof(scale) : 0;
        if (data && !model) fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [WorldEditArt]\n",
                                    ed_art_keys[i].model);
        if (data && ed_art_keys[i].scale && !scale)
            fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [WorldEditMisc]\n", ed_art_keys[i].scale);
    }
}

void Ed_FreeModels(void) {
    Ed_ModelsClose();
    W3_FreeModelTables(&edm.tables);
    free(edm.ents), free(edm.picks);
    edm.ents = NULL, edm.picks = NULL, edm.cap = 0;
}

/* Keep the viewport from retaining a released light across a tab switch or an edit of Map Properties. */
static void Ed_ReleaseLights(void) {
    if (edm.terrain) ed.re->ReleaseModel(edm.terrain);
    if (edm.unit) ed.re->ReleaseModel(edm.unit);
    ed.view.terrainLightModel = ed.view.entityLightModel = edm.terrain = edm.unit = NULL;
    edm.ground = edm.light = 0;
}

/* The open map's models let go: the next map resolves its own, its imports among them. */
void Ed_ModelsClose(void) {
    Ed_ReleaseLights();
    FOR_LOOP(i, ED_MODEL_SLOTS) if (edm.slots[i].model) ed.re->ReleaseModel(edm.slots[i].model);
    memset(edm.slots, 0, sizeof(edm.slots));
    Ed_ClickHelpClose();
    edm.used = 0, edm.full = false;
    ed.view.entities = NULL, ed.view.num_entities = 0;
}

/* Whether the game data holds a file: a doodad's variation that its row advertises but the data lacks falls back to
 * the model without the number, as the game spawns it. */
static bool Ed_FileExists(cstring_t path) {
    void *buf;
    int const size = ed.ei.FS_ReadFile(path, &buf);
    if (size >= 0) ed.ei.FS_FreeFile(buf);
    return size >= 0;
}

/* A model through the renderer; NULL, released, when it does not load (the renderer gives an empty one). */
static model_t *Ed_LoadModel(cstring_t path) {
    modelInfo_t info;
    model_t *model = path[0] ? ed.re->LoadModel(path) : NULL;
    if (model && !ed.re->GetModelInfo(model, &info)) ed.re->ReleaseModel(model), model = NULL;
    return model;
}

/* Use the same light pair as the map script. The editor has no server clock, so preview steady noon. Without
 * these models the viewport missed the tileset's ambient and directional light around lamps and torches. */
static void Ed_ViewLights(void) {
    w3iFile_t const terrain = { .ground = ed.doc.w3e->tileset };
    w3iFile_t const *map = ed.doc.w3i ? ed.doc.w3i : &terrain;
    if (edm.ground != map->ground || edm.light != map->light) {
        stbIniCache_t data = { 0 };
        char *text = Ed_ReadText("UI\\WorldEditData.txt");
        Ed_ReleaseLights();
        edm.ground = map->ground, edm.light = map->light;
        if (text && Stb_IniCacheLoadBuffer(&data, text)) {
            w3JassEnv_t env;
            W3_JassEnv(&data, map, &env);
            if (env.terrainLight) edm.terrain = Ed_LoadModel(env.terrainLight);
            if (env.unitLight) edm.unit = Ed_LoadModel(env.unitLight);
        }
        if (!edm.terrain || !edm.unit)
            fprintf(stderr, "editor: incomplete day/night lighting for %s\n", ed.doc.path);
        Stb_IniCacheFree(&data);
        free(text);
    }
    ed.view.terrainLightModel = edm.terrain;
    ed.view.entityLightModel = edm.unit;
    ed.view.environmentPhase = 0.5f;
}

/* A type's model as World Editor shows it: its row's (through the map's object data), else World Editor's art for a
 * start location, a random unit or building or an id no table lists, and its InvalidModel where the model does not
 * load; a marker where nothing loads. Logged once for the type. */
static void Ed_ResolveModel(edModel_t *m) {
    w3MapObjects_t objs = { { NULL } };
    w3ModelTable_t table = W3_MODEL_TABLES;
    cstring_t file;
    PATHSTR path = "";
    FOR_LOOP(i, W3_MODEL_TABLES) {
        w3MapFile_t const *f = W3Map_Find(&ed.doc.map, ed_object_files[i]);
        objs.files[i] = f ? f->data : NULL;
    }
    bool const units = m->layer == LAYER_UNITS;
    w3ModelRow_t const *base = W3_MapModelRow(&edm.tables, &objs, units, m->id, &table, &file);
    w3ModelRow_t row = base ? *base : (w3ModelRow_t){ 0 };
    row.file = file ? (char *)file : row.file;
    int32_t art = units && m->id == W3_START_LOCATION ? ART_START : units && m->id == W3_RANDOM_UNIT ? ART_RANDOM_UNIT :
                  units && m->id == W3_RANDOM_BUILDING ? ART_RANDOM_BUILDING : !base ? ART_INVALID_OBJECT : -1;
    if (art < 0 && W3_RowModel(&row, table, m->variation, Ed_FileExists, path, sizeof(path)))
        m->model = Ed_LoadModel(path);
    if (art < 0 && !m->model) {
        fprintf(stderr, "editor: %.4s's model %s does not load; World Editor's InvalidModel stands in\n",
                (char const *)&m->id, path[0] ? path : "(none)");
        art = ART_INVALID_MODEL, Ed_AssetInvalid(m->id, table, path); /* a Console row that opens the type */
    }
    if (art >= 0 && !(m->model = Ed_LoadModel(edm.art[art])))
        fprintf(stderr, "editor: %.4s shows World Editor's %s, which does not load (%s); a marker stands in\n",
                (char const *)&m->id, ed_art_keys[art].model, edm.art[art][0] ? edm.art[art] : "not in the data");
    m->unit = units && art != ART_START;
    m->scale = art >= 0 ? edm.art_scale[art] : table == W3_MODEL_UNITS || table == W3_MODEL_ITEMS ? row.scale : 0;
    m->radius = base ? W3_SelectionRadius(table, row.sel, row.radius) : W3_SEL_DEFAULT;
    m->team = row.team, m->custom = row.custom, m->helper = base && row.helper;
    if (table == W3_MODEL_UNITS || (table == W3_MODEL_DESTRUCTS && art < 0)) {
        m->tint = MAKE(color32_t, BZ_CLAMP_U8(row.tint[0]), BZ_CLAMP_U8(row.tint[1]), BZ_CLAMP_U8(row.tint[2]), 255);
        m->tinted = row.tint[0] != 255 || row.tint[1] != 255 || row.tint[2] != 255;
    }
    /* A tree's classic shadow is a separate texture, absent from the baked war3map.shd (SP_SpawnDestructable). */
    if (table == W3_MODEL_DESTRUCTS && art < 0) {
        if (W3_AssetPath(row.skin)) m->skin = ed.re->LoadTexture(row.skin);
        if (W3_AssetPath(row.shadow)) {
            int const n = snprintf(path, sizeof(path), "ReplaceableTextures\\Shadows\\%s.blp", row.shadow);
            if (n <= 0 || (size_t)n >= sizeof(path))
                fprintf(stderr, "editor: shadow path too long for %.4s\n", (char const *)&m->id);
            else if (Ed_FileExists(path)) m->shadow = ed.re->LoadTexture(path);
            else fprintf(stderr, "editor: %.4s has no shadow texture %s\n", (char const *)&m->id, path);
        }
    }
}

/* The type a placement shows, resolved the first time a frame asks; NULL when the slots are full (logged). */
static edModel_t *Ed_ModelOf(edLayer_t layer, uint32_t id, uint32_t variation) {
    variation = layer == LAYER_UNITS ? 0 : variation; /* a unit's model has no variations */
    uint32_t at = (id * ED_HASH_ID ^ (variation + (uint32_t)layer * 256) * ED_HASH_VAR) & (ED_MODEL_SLOTS - 1);
    for (;; at = (at + 1) & (ED_MODEL_SLOTS - 1)) {
        edModel_t *m = &edm.slots[at];
        if (m->used && m->id == id && m->variation == variation && m->layer == layer) return m;
        if (m->used) continue;
        if (edm.used >= ED_MODEL_SLOTS / 2) {
            if (!edm.full) fprintf(stderr, "editor: the map places more than %u types; the rest are markers\n",
                                   ED_MODEL_SLOTS / 2);
            edm.full = true;
            return NULL;
        }
        *m = (edModel_t){ .id = id, .variation = variation, .layer = layer, .used = true };
        edm.used++;
        Ed_ResolveModel(m);
        return m;
    }
}

edModel_t const *Ed_RecordModel(edLayer_t layer, uint32_t index) {
    edList_t const *list = layer <= LAYER_UNITS ? Ed_List(layer) : NULL; /* a region or camera has no model */
    if (!list || index >= ARRAY_COUNT(list->recs)) return NULL;
    uint8_t const *rec = list->recs + (size_t)index * ed_places[layer].size;
    /* Both records begin with id and variation (dooDoodad_t, dooUnit_t). */
    return Ed_ModelOf(layer, ((uint32_t const *)rec)[0], ((uint32_t const *)rec)[1]);
}

/* A placement as an entity: its model at its position, facing and scale, a unit in its owner's or its own colour. */
static renderEntity_t Ed_Entity(edModel_t const *m, dooDoodad_t const *d, dooUnit_t const *u, uint32_t neutral) {
    float const *pos = d ? d->pos : u->pos, *scale = d ? d->scale : u->scale;
    uint32_t owner = PLAYER_NEUTRAL_PASSIVE;
    /* TODO: a placement owned by a slot no player of the game holds is shown neutral passive's; the game skips it. */
    if (u && !W3_SlotPlayer(u->player, neutral, &owner)) owner = PLAYER_NEUTRAL_PASSIVE;
    renderEntity_t e = { .origin = { pos[0], pos[1], pos[2] }, .model = m->model, .skin = m->skin,
                         .angle = d ? d->angle : u->angle, .scale = m->scale > 0 ? m->scale : scale[0],
                         .radius = m->radius, .owner = owner, .team = owner, .tint = m->tint, .tint_valid = m->tinted };
    if (u && m->unit) e.team = W3_UnitColor(m->team, m->custom, (int32_t)u->color, owner);
    ed.re->SetEntityAnimFrame(m->model, "stand", &e);
    return e;
}

/* Room for the frame's entities: every placement and the preview. */
static bool Ed_Room(uint32_t n) {
    if (n <= edm.cap) return true;
    renderEntity_t *ents = realloc(edm.ents, n * sizeof(*ents));
    edm.ents = ents ? ents : edm.ents;
    edPick_t *picks = ents ? realloc(edm.picks, n * sizeof(*picks)) : NULL;
    edm.picks = picks ? picks : edm.picks;
    if (!ents || !picks) return fprintf(stderr, "editor: out of memory for %u entities\n", n), false;
    edm.cap = n;
    return true;
}

/* The frame's entities into the view: the placements of the shown layers that have a model, the selected one with
 * its selection circle, and the chosen object of either palette where a click would place it. An entity's number
 * is its index + 1 (the renderer's picking ignores 0), up to MAX_GAME_ENTITIES; the previews have none. TODO: World
 * Editor 1.29.2's preview is not compared; it is drawn as the placement would be, red where it is refused. */
void Ed_DrawModels(void) {
    edList_t const *doo = Ed_List(LAYER_DOODADS), *units = Ed_List(LAYER_UNITS);
    uint32_t const nd = doo ? ARRAY_COUNT(doo->recs) : 0, nu = units ? ARRAY_COUNT(units->recs) : 0;
    uint32_t const neutral = W3_NeutralSlot(ed.doc.w3i); /* the neutral players' first slot */
    uint32_t n = 0;
    dooDoodad_t preview;
    dooUnit_t unit;
    Ed_ViewLights();
    ed.view.entities = NULL, ed.view.num_entities = 0;
    if (!Ed_Room(2 * (nd + nu) + 2)) return; /* each placement, its click helper, the two previews */
    FOR_LOOP(i, nd + nu) {
        edLayer_t const layer = i < nd ? LAYER_DOODADS : LAYER_UNITS;
        uint32_t const index = i < nd ? i : i - nd;
        edModel_t const *m = ed.layers[layer] ? Ed_RecordModel(layer, index) : NULL;
        if (!m || !m->model || n >= MAX_GAME_ENTITIES - 1) continue;
        dooDoodad_t const *d = layer == LAYER_DOODADS ? &((dooDoodad_t const *)doo->recs)[index] : NULL;
        dooUnit_t const *u = layer == LAYER_UNITS ? &((dooUnit_t const *)units->recs)[index] : NULL;
        edm.ents[n] = Ed_Entity(m, d, u, neutral);
        edm.ents[n].shadow = m->shadow;
        edm.ents[n].number = n + 1;
        if (Ed_Selected(layer, index)) edm.ents[n].flags |= RF_SELECTED;
        edm.picks[n++] = (edPick_t){ layer, (int32_t)index };
        /* its click helper picks the same placement */
        if (m->helper && n < MAX_GAME_ENTITIES - 1 && Ed_ClickHelper(&edm.ents[n - 1], &edm.ents[n]))
            edm.ents[n].number = n + 1, edm.picks[n] = edm.picks[n - 1], n++;
    }
    uint32_t const placed = n;
    edModel_t const *m = Ed_Placing(&preview) ? Ed_ModelOf(LAYER_DOODADS, preview.id, preview.variation) : NULL;
    if (m && m->model) edm.ents[n++] = Ed_Entity(m, &preview, NULL, neutral);
    m = Ed_UnitPlacing(&unit) ? Ed_ModelOf(LAYER_UNITS, unit.id, 0) : NULL;
    if (m && m->model) edm.ents[n++] = Ed_Entity(m, NULL, &unit, neutral);
    if (n > placed) Ed_GhostTint(&edm.ents[n - 1]); /* red where the pathing refuses it (ed_ghost.c) */
    ed.view.entities = edm.ents, ed.view.num_entities = n;
}

/* The placement whose model is under the pointer in the last frame, nearest the camera. */
bool Ed_PickModel(float x, float y, edPick_t *pick) {
    uint32_t number;
    if (!ed.view.num_entities || !ed.re->TraceEntity(&ed.view, x * ed.scale, y * ed.scale, &number) || !number)
        return false;
    if (number > ed.view.num_entities) return false;
    *pick = edm.picks[number - 1];
    return true;
}
