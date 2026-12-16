/*
 * ed_ai.c - AI backdoor commands for inspecting and editing placed objects, regions, cameras and map lifecycle
 * (docs/editor/ai-bridge.md). Every mutation uses the document's real commands (Ed_Place, Ed_Move, Ed_Modify,
 * Ed_Delete, Ed_Undo, Ed_Redo) so the user can watch edits live and undo any AI step with Ctrl+Z.
 */
#include "ed_ai.h"
#include "ed_agent.h"
#include "ed_agent_follow.h"
#include "ed_batch.h"
#include "ed_changes.h"
#include "ed_control.h"
#include "ed_doodad.h"
#include "ed_props.h"
#include "ed_region.h"
#include "ed_unit.h"
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>

#define ED_AI_LIST_DEF 100 // default maximum rows ed_list returns when no limit is given
#define ED_AI_LIST_MAX 500 // hard cap per ed_list call so one query stays within bridge limits

/* Named layer lookup for ed_list, ed_move_obj and ed_delete_obj. */
static struct { cstring_t name; edLayer_t layer; } const ed_ai_layers[] = {
    { "doodads", LAYER_DOODADS },
    { "units", LAYER_UNITS },
    { "regions", LAYER_REGIONS },
    { "cameras", LAYER_CAMERAS },
};

/* ed_spawn's owner words for the neutral players, whose numbers a map counts from 12 or from 24 (W3_NeutralSlot):
 * Neutral Hostile is the first, Neutral Passive W3_PASSIVE after it, as the Unit palette lists them. */
static struct { cstring_t name; uint32_t past; } const ed_ai_neutrals[] = {
    { "hostile", 0 },
    { "passive", W3_PASSIVE },
};

/* The user's palette, chosen objects, Unit palette menus and brush, which ed_spawn's Ed_UnitChoose takes over to
 * place: put back after the placement, as Unity's and Unreal's scripting never change the active tool. Before, the
 * user's next click placed the AI's unit. */
typedef struct {
    edPaletteKind_t palette;
    int32_t doodad, unit, tool;
    uint32_t owner, race, melee, level, cls;
} edAITool_t;

void Ed_Reply(cstring_t fmt, ...) {
    char line[ED_AI_LINE];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    fprintf(stderr, "editor: %s\n", line);
    ed.ei.Reply(line);
}

void Ed_ReplyError(cstring_t fmt, ...) {
    char msg[ED_AI_LINE - 8], line[ED_AI_LINE];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);
    snprintf(line, sizeof(line), "error: %s", msg);
    fprintf(stderr, "editor: %s\n", line);
    ed.ei.Reply(line);
    Ed_AgentError(msg); /* the running request's card counts it (ed_agent.c) */
}

bool Ed_AINeedMap(cstring_t cmd) {
    if (!ed.doc.open) Ed_ReplyError("%s: no map is open", cmd);
    return ed.doc.open;
}

bool Ed_AIId(cstring_t arg, uint32_t *out) {
    if (!arg || strlen(arg) != 4) return false;
    memcpy(out, arg, 4);
    return true;
}

cstring_t Ed_AIIdStr(uint32_t id, char out[5]) { return memcpy(out, &id, 4), out[4] = '\0', out; }

bool Ed_AIFloat(cstring_t arg, float *out) {
    char *end = NULL;
    float const v = strtof(arg ? arg : "", &end);
    return arg && *arg && !*end && isfinite(v) ? (*out = v, true) : false;
}

bool Ed_AIInt(cstring_t arg, int32_t *out) {
    char *end = NULL;
    long const v = strtol(arg ? arg : "", &end, 10);
    return arg && *arg && !*end && v >= INT32_MIN && v <= INT32_MAX ? (*out = (int32_t)v, true) : false;
}

static bool Ed_AILayer(cstring_t name, edLayer_t *out) {
    FOR_LOOP(i, sizeof(ed_ai_layers) / sizeof(*ed_ai_layers))
        if (!strcasecmp(name, ed_ai_layers[i].name)) return *out = ed_ai_layers[i].layer, true;
    return false;
}

/* A placed record as the AI names it: its index in the list, or #N, its creation number (Ed_RecRef), which stays
 * with the record while the user adds and deletes others before it; an index read before such an edit named another
 * record after it. Cameras have no creation number. False, the error replied, when no record or several answer. */
static bool Ed_AIRef(cstring_t cmd, edLayer_t layer, cstring_t arg, uint32_t *out) {
    edList_t const *list = Ed_List(layer);
    uint32_t const total = list ? ARRAY_COUNT(list->recs) : 0, size = (uint32_t)ed_places[layer].size;
    uint32_t found = 0;
    int32_t n = 0;
    if (arg[0] != '#') {
        if (Ed_AIInt(arg, &n) && n >= 0 && (uint32_t)n < total) return *out = (uint32_t)n, true;
        return Ed_ReplyError("%s: index %s out of range", cmd, arg), false;
    }
    if (layer == LAYER_CAMERAS) return Ed_ReplyError("%s: cameras have no creation number; name one by index", cmd), false;
    if (!Ed_AIInt(arg + 1, &n) || n < 0) return Ed_ReplyError("%s: %s is no creation number", cmd, arg), false;
    FOR_LOOP(i, total) if (Ed_RecRef(layer, list->recs + i * size) == (uint32_t)n) *out = i, found++;
    if (!found) return Ed_ReplyError("%s: no record is %s", cmd, arg), false;
    if (found > 1) return Ed_ReplyError("%s: %u records are %s; name one by index", cmd, found, arg), false;
    return true;
}

/* Format a comma-separated list of four-character ids (ground tiles or cliff types) into out. */
void Ed_AIIdList(uint32_t const *ids, uint32_t count, char *out, size_t size) {
    size_t n = 0;
    char id[5];
    out[0] = '\0';
    FOR_LOOP(i, count) if (n < size)
        n += (size_t)snprintf(out + n, size - n, "%s%s", i ? "," : "", Ed_AIIdStr(ids[i], id));
}

/* ed_info: map metadata, world bounds, tile/cliff palettes, players and counts. */
static void Ed_Info_f(void) {
    if (!Ed_AINeedMap("ed_info")) return;
    w3eFile_t const *w3e = ed.doc.w3e;
    w3iFile_t const *w3i = ed.doc.w3i;
    float r[4];
    char tiles[256], cliffs[256], players[1024];
    Ed_MapRect(r);
    edList_t const *dl = Ed_List(LAYER_DOODADS), *ul = Ed_List(LAYER_UNITS);
    edList_t const *rl = Ed_List(LAYER_REGIONS), *cl = Ed_List(LAYER_CAMERAS);
    Ed_Reply("info map=\"%s\" disk=\"%s\" dirty=%d tileset=%c size=%ux%u bounds=%g,%g,%g,%g doodads=%u units=%u "
             "regions=%u cameras=%u history=%u/%u rev=%u", ed.doc.path, ed.doc.disk, Ed_Dirty(), w3e->tileset,
             w3e->width - 1, w3e->height - 1, r[0], r[1], r[2], r[3], dl ? ARRAY_COUNT(dl->recs) : 0,
             ul ? ARRAY_COUNT(ul->recs) : 0, rl ? ARRAY_COUNT(rl->recs) : 0, cl ? ARRAY_COUNT(cl->recs) : 0,
             ed.doc.done, ed.doc.count, Ed_Rev());
    Ed_AIIdList(w3e->grounds, ARRAY_COUNT(w3e->grounds), tiles, sizeof(tiles));
    Ed_AIIdList(w3e->cliffs, ARRAY_COUNT(w3e->cliffs), cliffs, sizeof(cliffs));
    Ed_Reply("tiles %s", tiles);
    Ed_Reply("cliffs %s", cliffs);
    if (!w3i) return;
    size_t n = 0;
    players[0] = '\0';
    FOR_EACH_ARRAY(w3iPlayer_t, p, w3i->playerList) if (n < sizeof(players))
        n += (size_t)snprintf(players + n, sizeof(players) - n, "%s%u:%u:%u:%s", n ? "," : "", p->number, p->type,
                              p->race, W3_TextOf(Ed_AIWts(), p->name)); /* the name, not its TRIGSTR_ key */
    Ed_Reply("players %s", players);
}

/* ed_list <units|doodads|regions|cameras> [offset] [limit]: dump placed records with indices and key properties. */
static void Ed_List_f(void) {
    edLayer_t layer;
    int32_t off = 0, lim = ED_AI_LIST_DEF;
    if (!Ed_AINeedMap("ed_list")) return;
    if (ed.ei.Argc() < 2 || ed.ei.Argc() > 4 || !Ed_AILayer(ed.ei.Argv(1), &layer) ||
        (ed.ei.Argc() >= 3 && (!Ed_AIInt(ed.ei.Argv(2), &off) || off < 0)) ||
        (ed.ei.Argc() == 4 && (!Ed_AIInt(ed.ei.Argv(3), &lim) || lim < 1)))
        return Ed_ReplyError("usage: ed_list <units|doodads|regions|cameras> [offset] [limit]");
    edList_t const *list = Ed_List(layer);
    uint32_t const total = list ? ARRAY_COUNT(list->recs) : 0;
    uint32_t const end = MIN(total, (uint32_t)off + (uint32_t)MIN(lim, ED_AI_LIST_MAX));
    Ed_Reply("list %s total=%u offset=%d count=%u", ed.ei.Argv(1), total, off, (uint32_t)off < end ? end - (uint32_t)off : 0);
    for (uint32_t i = (uint32_t)off; i < end; i++) {
        char id[5];
        if (layer == LAYER_UNITS) {
            dooUnit_t const *u = &((dooUnit_t const *)list->recs)[i];
            Ed_Reply("unit %u ref=#%u id=%s owner=%u pos=%g,%g,%g facing=%g hp=%d mp=%d gold=%u level=%u", i,
                     u->editorId, Ed_AIIdStr(u->id, id), u->player, u->pos[0], u->pos[1], u->pos[2], RAD2DEG(u->angle), u->life,
                     u->mana, u->gold, u->level);
        } else if (layer == LAYER_DOODADS) {
            dooDoodad_t const *d = &((dooDoodad_t const *)list->recs)[i];
            Ed_Reply("doodad %u ref=#%u id=%s pos=%g,%g,%g facing=%g scale=%g,%g,%g var=%u life=%u", i,
                     d->editorId, Ed_AIIdStr(d->id, id), d->pos[0], d->pos[1], d->pos[2], RAD2DEG(d->angle), d->scale[0],
                     d->scale[1], d->scale[2], d->variation, d->life);
        } else if (layer == LAYER_REGIONS) {
            w3rRegion_t const *g = &((w3rRegion_t const *)list->recs)[i];
            Ed_Reply("region %u ref=#%u id=%u name=\"%s\" rect=%g,%g,%g,%g", i, g->index, g->index, g->name ? g->name : "",
                     g->rect[0], g->rect[1], g->rect[2], g->rect[3]);
        } else {
            w3cCamera_t const *c = &((w3cCamera_t const *)list->recs)[i];
            Ed_Reply("camera %u name=\"%s\" target=%g,%g z=%g dist=%g aoa=%g rot=%g fov=%g far=%g", i,
                     c->name ? c->name : "", c->target[0], c->target[1], c->zoffset, c->distance, c->aoa,
                     c->rotation, c->fov, c->farz);
        }
    }
}

/* An owner as ed_spawn takes it: a player number, or a neutral's word as this map numbers that neutral. */
static bool Ed_AIOwner(cstring_t text, int32_t *out) {
    FOR_LOOP(i, sizeof(ed_ai_neutrals) / sizeof(*ed_ai_neutrals))
        if (!strcasecmp(text, ed_ai_neutrals[i].name))
            return *out = (int32_t)(W3_NeutralSlot(ed.doc.w3i) + ed_ai_neutrals[i].past), true;
    return Ed_AIInt(text, out);
}

static edAITool_t Ed_AIToolSave(void) {
    return (edAITool_t){ .palette = edd.palette, .doodad = edd.object, .unit = edu.object, .tool = ed.brush.tool,
                         .owner = edu.owner, .race = edu.race, .melee = edu.melee, .level = edu.level, .cls = edu.cls };
}

static void Ed_AIToolRestore(edAITool_t const *t) {
    edd.palette = t->palette, edd.object = t->doodad, edu.object = t->unit, ed.brush.tool = t->tool;
    edu.owner = t->owner, edu.race = t->race, edu.melee = t->melee, edu.level = t->level, edu.cls = t->cls;
}

/* ed_spawn <id4cc> <player|hostile|passive> <x> <y> [facing]: place a unit, building, hero, item or start location as
 * one undoable edit, leaving the user's palette and brush as they were. */
static void Ed_Spawn_f(void) {
    uint32_t id = 0;
    int32_t owner_num = 0;
    float x = 0, y = 0, deg = 0;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_spawn")) return;
    if (argc < 5 || argc > 6 || !Ed_AIId(ed.ei.Argv(1), &id) || !Ed_AIOwner(ed.ei.Argv(2), &owner_num) ||
        !Ed_AIFloat(ed.ei.Argv(3), &x) || !Ed_AIFloat(ed.ei.Argv(4), &y) || (argc == 6 && !Ed_AIFloat(ed.ei.Argv(5), &deg)))
        return Ed_ReplyError("usage: ed_spawn <id4cc> <player|hostile|passive> <x> <y> [facing]");
    uint32_t oi = 0;
    while (oi < edu.num_owners && (int32_t)edu.owners[oi].value != owner_num) oi++;
    if (oi >= edu.num_owners) return Ed_ReplyError("ed_spawn: unknown player %d", owner_num);
    if (Ed_FollowPoint(x, y)) return;
    edAITool_t const tool = Ed_AIToolSave();
    if (!Ed_UnitChoose(id, oi)) return Ed_ReplyError("ed_spawn: unit %s is not available for player %d", ed.ei.Argv(1), owner_num);
    float const rad = W3_Radians(deg);
    bool const placed = Ed_UnitPlaceTurned(x, y, argc == 6 ? &rad : NULL);
    Ed_AIToolRestore(&tool);
    if (!placed) return Ed_ReplyError("ed_spawn %s: placement failed at %g %g", ed.ei.Argv(1), x, y);
    edCmd_t const *cmd = Ed_UndoCmd();
    uint32_t const idx = cmd && cmd->layer == LAYER_UNITS ? cmd->index : 0;
    float const *pos = cmd && cmd->layer == LAYER_UNITS ? Ed_Pos(LAYER_UNITS, idx) : (float[]){ x, y, 0 };
    uint32_t const ref = cmd && cmd->layer == LAYER_UNITS ? ((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[idx].editorId : 0;
    Ed_Reply("spawned unit %u ref=#%u id=%s owner=%d pos=%g,%g,%g", idx, ref, ed.ei.Argv(1), owner_num, pos[0], pos[1], pos[2]);
}

/* ed_doodad <id4cc> <x> <y> [facing] [scale] [variation]: place a doodad or destructable as one undoable edit. */
static void Ed_Doodad_f(void) {
    uint32_t id = 0;
    float x = 0, y = 0, deg = 0, scale = 1.0f;
    int32_t var = -1;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_doodad")) return;
    if (argc < 4 || argc > 7 || !Ed_AIId(ed.ei.Argv(1), &id) || !Ed_AIFloat(ed.ei.Argv(2), &x) ||
        !Ed_AIFloat(ed.ei.Argv(3), &y) || (argc >= 5 && !Ed_AIFloat(ed.ei.Argv(4), &deg)) ||
        (argc >= 6 && (!Ed_AIFloat(ed.ei.Argv(5), &scale) || scale <= 0)) ||
        (argc == 7 && (!Ed_AIInt(ed.ei.Argv(6), &var) || var < 0)))
        return Ed_ReplyError("usage: ed_doodad <id4cc> <x> <y> [facing] [scale] [variation]");
    edList_t const *list = Ed_List(LAYER_DOODADS);
    w3Site_t site;
    if (!list || !Ed_DoodadSite(id, &site))
        return Ed_ReplyError("ed_doodad: unknown doodad/destructable %s", ed.ei.Argv(1));
    if (Ed_FollowPoint(x, y)) return;
    float const rad = W3_Radians(deg);
    if (argc >= 5) site.turn = &rad;
    dooDoodad_t d = W3_NewPlacement(&site, (float[]){ x, y }, &edd.rng);
    if (argc >= 6) d.scale[0] = d.scale[1] = d.scale[2] = scale;
    if (argc == 7) d.variation = (uint32_t)var;
    dooDoodad_t const *recs = (dooDoodad_t const *)list->recs;
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) d.editorId = MAX(d.editorId, recs[i].editorId + 1);
    if (!Ed_Place(LAYER_DOODADS, &d)) return Ed_ReplyError("ed_doodad %s: placement failed", ed.ei.Argv(1));
    uint32_t const idx = ARRAY_COUNT(list->recs) - 1;
    Ed_Reply("placed doodad %u ref=#%u id=%s pos=%g,%g,%g facing=%g scale=%g var=%u", idx, d.editorId, ed.ei.Argv(1),
             d.pos[0], d.pos[1], d.pos[2], RAD2DEG(d.angle), d.scale[0], d.variation);
}

/* ed_region <name> <minx> <miny> <maxx> <maxy>: create a named region snapped to W3_REGION_GRID as one undoable edit. */
static void Ed_Region_f(void) {
    float a[2], b[2], rect[4];
    if (!Ed_AINeedMap("ed_region")) return;
    if (ed.ei.Argc() != 6 || !Ed_AIFloat(ed.ei.Argv(2), &a[0]) || !Ed_AIFloat(ed.ei.Argv(3), &a[1]) ||
        !Ed_AIFloat(ed.ei.Argv(4), &b[0]) || !Ed_AIFloat(ed.ei.Argv(5), &b[1]))
        return Ed_ReplyError("usage: ed_region <name> <minx> <miny> <maxx> <maxy>");
    cstring_t const name = ed.ei.Argv(1);
    w3rFile_t const *w3r = ed.doc.place[LAYER_REGIONS];
    if (!w3r) return Ed_ReplyError("ed_region: map has no war3map.w3r");
    if (!Ed_NameOk(LAYER_REGIONS, -1, name)) return Ed_ReplyError("ed_region: invalid or duplicate name \"%s\"", name);
    W3_RegionRect(a, b, rect);
    if (Ed_FollowPoint((rect[0] + rect[2]) / 2, (rect[1] + rect[3]) / 2)) return;
    w3rRegion_t g;
    if (!W3_NewRegion(w3r, edr.text[R_REGION], rect, &g)) return Ed_ReplyError("ed_region: out of memory");
    char *copy = W3_StrDup(name);
    if (!copy) return W3_ReleaseRecord(W3F_W3R, &g), Ed_ReplyError("ed_region: out of memory");
    free(g.name), g.name = copy;
    if (!Ed_Place(LAYER_REGIONS, &g)) return W3_ReleaseRecord(W3F_W3R, &g), Ed_ReplyError("ed_region: placement failed");
    Ed_Reply("created region %u ref=#%u name=\"%s\" rect=%g,%g,%g,%g", ARRAY_COUNT(w3r->regions) - 1, g.index, name,
             g.rect[0], g.rect[1], g.rect[2], g.rect[3]);
}

/* ed_cam_add <name> <x> <y> [dist] [aoa] [rot]: create a named camera as one undoable edit. */
static void Ed_CamAdd_f(void) {
    float x = 0, y = 0, dist = 1650.0f, aoa = 304.0f, rot = 90.0f;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_cam_add")) return;
    if (argc < 4 || argc > 7 || !Ed_AIFloat(ed.ei.Argv(2), &x) || !Ed_AIFloat(ed.ei.Argv(3), &y) ||
        (argc >= 5 && !Ed_AIFloat(ed.ei.Argv(4), &dist)) || (argc >= 6 && !Ed_AIFloat(ed.ei.Argv(5), &aoa)) ||
        (argc == 7 && !Ed_AIFloat(ed.ei.Argv(6), &rot)))
        return Ed_ReplyError("usage: ed_cam_add <name> <x> <y> [dist] [aoa] [rot]");
    cstring_t const name = ed.ei.Argv(1);
    w3cFile_t const *w3c = ed.doc.place[LAYER_CAMERAS];
    if (!w3c) return Ed_ReplyError("ed_cam_add: map has no war3map.w3c");
    if (!Ed_NameOk(LAYER_CAMERAS, -1, name)) return Ed_ReplyError("ed_cam_add: invalid or duplicate name \"%s\"", name);
    w3cCamera_t view, c;
    if (Ed_FollowPoint(x, y)) return;
    Ed_ViewCamera(&view);
    view.target[0] = x, view.target[1] = y, view.distance = dist, view.aoa = aoa, view.rotation = rot;
    if (!W3_NewCamera(w3c, edr.text[R_CAMERA], &view, &c)) return Ed_ReplyError("ed_cam_add: out of memory");
    char *copy = W3_StrDup(name);
    if (!copy) return W3_ReleaseRecord(W3F_W3C, &c), Ed_ReplyError("ed_cam_add: out of memory");
    free(c.name), c.name = copy;
    if (!Ed_Place(LAYER_CAMERAS, &c)) return W3_ReleaseRecord(W3F_W3C, &c), Ed_ReplyError("ed_cam_add: placement failed");
    Ed_Reply("created camera %u name=\"%s\" target=%g,%g dist=%g", ARRAY_COUNT(w3c->cameras) - 1, name, x, y, dist);
}

/* ed_move_obj <units|doodads|regions|cameras> <index|#N> <x> <y>: move a placed record as one undoable edit. */
static void Ed_MoveObj_f(void) {
    edLayer_t layer;
    uint32_t idx = 0;
    float x = 0, y = 0;
    if (!Ed_AINeedMap("ed_move_obj")) return;
    if (ed.ei.Argc() != 5 || !Ed_AILayer(ed.ei.Argv(1), &layer) || !Ed_AIFloat(ed.ei.Argv(3), &x) ||
        !Ed_AIFloat(ed.ei.Argv(4), &y))
        return Ed_ReplyError("usage: ed_move_obj <units|doodads|regions|cameras> <index|#N> <x> <y>");
    if (!Ed_AIRef("ed_move_obj", layer, ed.ei.Argv(2), &idx)) return;
    if (Ed_FollowPoint(x, y)) return;
    edList_t const *list = Ed_List(layer);
    if (layer == LAYER_REGIONS) {
        w3rRegion_t copy;
        w3rRegion_t const *src = &((w3rRegion_t const *)list->recs)[idx];
        if (!W3_CopyRegion(src, &copy)) return Ed_ReplyError("ed_move_obj: out of memory");
        float const dx = W3_RegionSnap(x - (src->rect[0] + src->rect[2]) * 0.5f);
        float const dy = W3_RegionSnap(y - (src->rect[1] + src->rect[3]) * 0.5f);
        copy.rect[0] += dx, copy.rect[2] += dx, copy.rect[1] += dy, copy.rect[3] += dy;
        Ed_Modify(LAYER_REGIONS, idx, &copy);
    } else if (layer == LAYER_CAMERAS) {
        w3cCamera_t copy;
        if (!W3_CopyCamera(&((w3cCamera_t const *)list->recs)[idx], &copy))
            return Ed_ReplyError("ed_move_obj: out of memory");
        copy.target[0] = x, copy.target[1] = y;
        Ed_Modify(LAYER_CAMERAS, idx, &copy);
    } else {
        float const *p = Ed_Pos(layer, idx);
        float const from[2] = { p[0], p[1] }, to[2] = { x, y };
        Ed_Move(layer, idx, from, to);
    }
    Ed_Reply("moved %s %u to %g,%g", ed.ei.Argv(1), idx, x, y);
}

/* ed_delete_obj <units|doodads|regions|cameras> <index|#N>: delete a placed record as one undoable edit. */
static void Ed_DeleteObj_f(void) {
    edLayer_t layer;
    uint32_t idx = 0;
    if (!Ed_AINeedMap("ed_delete_obj")) return;
    if (ed.ei.Argc() != 3 || !Ed_AILayer(ed.ei.Argv(1), &layer))
        return Ed_ReplyError("usage: ed_delete_obj <units|doodads|regions|cameras> <index|#N>");
    if (!Ed_AIRef("ed_delete_obj", layer, ed.ei.Argv(2), &idx)) return;
    if (Ed_FollowObject(layer, idx)) return;
    Ed_Delete(layer, idx);
    Ed_Reply("deleted %s %u", ed.ei.Argv(1), idx);
}

/* ed_unit_prop <index|#N> <owner|hp|mp|gold|level|str|agi|int|facing> <value>: edit one placed unit property; owner
 * takes ed_spawn's words too. */
static void Ed_UnitProp_f(void) {
    uint32_t idx = 0;
    int32_t iv = 0;
    float fv = 0;
    bool const owner = !strcasecmp(ed.ei.Argv(2), "owner");
    if (!Ed_AINeedMap("ed_unit_prop")) return;
    if (ed.ei.Argc() != 4 || !(owner ? Ed_AIOwner(ed.ei.Argv(3), &iv) : Ed_AIFloat(ed.ei.Argv(3), &fv)))
        return Ed_ReplyError("usage: ed_unit_prop <index|#N> <owner|hp|mp|gold|level|str|agi|int|facing> <value>");
    if (!Ed_AIRef("ed_unit_prop", LAYER_UNITS, ed.ei.Argv(1), &idx)) return;
    if (Ed_FollowObject(LAYER_UNITS, idx)) return;
    edList_t const *list = Ed_List(LAYER_UNITS);
    dooUnit_t copy;
    if (!W3_CopyRecord(W3F_UNITS, ed.doc.place[LAYER_UNITS], &((dooUnit_t const *)list->recs)[idx], &copy))
        return Ed_ReplyError("ed_unit_prop: out of memory");
    cstring_t const prop = ed.ei.Argv(2);
    iv = owner ? iv : (int32_t)lroundf(fv);
    if (owner && iv >= 0) copy.player = (uint32_t)iv;
    else if (!strcasecmp(prop, "hp")) copy.life = iv;
    else if (!strcasecmp(prop, "mp")) copy.mana = iv;
    else if (!strcasecmp(prop, "gold") && iv >= 0) copy.gold = (uint32_t)iv;
    else if (!strcasecmp(prop, "level") && iv >= 0) copy.level = (uint32_t)iv;
    else if (!strcasecmp(prop, "str") && iv >= 0) copy.stats[0] = (uint32_t)iv;
    else if (!strcasecmp(prop, "agi") && iv >= 0) copy.stats[1] = (uint32_t)iv;
    else if (!strcasecmp(prop, "int") && iv >= 0) copy.stats[2] = (uint32_t)iv;
    else if (!strcasecmp(prop, "facing")) copy.angle = W3_Radians(fv);
    else return W3_ReleaseRecord(W3F_UNITS, &copy), Ed_ReplyError("ed_unit_prop: unknown property or value %s=%s", prop, ed.ei.Argv(3));
    Ed_Modify(LAYER_UNITS, idx, &copy);
    Ed_Reply("unit %u %s=%s", idx, prop, ed.ei.Argv(3));
}

/* ed_undo [n] [force], ed_redo [n]: step undo/redo history by n edits (default 1). From a bridge request ed_undo stops
 * at an edit the user made (edCmd_t.req 0, ed_changes' by=user) unless force is given: an AI that counted its own
 * edits wrong took the user's work back without a word. A command file is the user's own script and is not held. */
static void Ed_UndoRedo(bool redo) {
    int32_t n = 1, args = ed.ei.Argc();
    cstring_t const cmd = redo ? "ed_redo" : "ed_undo";
    bool const force = !redo && args > 1 && !strcmp(ed.ei.Argv(args - 1), "force");
    if (!Ed_AINeedMap(cmd)) return;
    args -= force;
    if (args > 2 || (args == 2 && (!Ed_AIInt(ed.ei.Argv(1), &n) || n < 1)))
        return Ed_ReplyError(redo ? "usage: %s [count]" : "usage: %s [count] [force]", cmd);
    uint32_t done = 0;
    /* An open batch closes first, as Ed_Undo and Ed_Redo close it. Ed_CanRedo refuses while one is open, so the loop
     * never reached Ed_Redo, and ed_redo in a request between ed_begin and ed_end (how tools/oww_editor.py sends every
     * request) replied "redone 0". An empty batch joins nothing and keeps the redo branch; one with edits ends it. */
    Ed_BatchEnd();
    for (int32_t i = 0; i < n && (redo ? Ed_CanRedo() : Ed_CanUndo()); i++, done++) {
        if (!redo && !force && ed.ei.BridgeBusy() && !Ed_UndoCmd()->req) {
            Ed_ReplyError("ed_undo: the next edit to undo is the user's (by=user in ed_changes); %u of %d undone, "
                          "ed_undo force takes the user's edits back too", done, n);
            break;
        }
        redo ? Ed_Redo() : Ed_Undo();
    }
    Ed_Reply("%s %u history=%u/%u", redo ? "redone" : "undone", done, ed.doc.done, ed.doc.count);
}
static void Ed_Undo_f(void) { Ed_UndoRedo(false); }
static void Ed_Redo_f(void) { Ed_UndoRedo(true); }

static void Ed_Save_f(void) {
    if (!Ed_AINeedMap("ed_save")) return;
    if (!ed.doc.disk[0]) return Ed_ReplyError("ed_save: map has no disk path; use ed_saveas Maps\\Name.w3x");
    if (!Ed_Save()) return Ed_ReplyError("ed_save: %s", ed.status[0] ? ed.status : "failed");
    Ed_Reply("saved \"%s\"", ed.doc.path);
}

static void Ed_SaveAs_f(void) {
    if (!Ed_AINeedMap("ed_saveas")) return;
    if (ed.ei.Argc() != 2) return Ed_ReplyError("usage: ed_saveas <Maps\\...\\name.w3x>");
    if (!Ed_SaveAs(ed.ei.Argv(1))) return Ed_ReplyError("ed_saveas: %s", ed.status[0] ? ed.status : "failed");
    Ed_Reply("saved \"%s\" disk=\"%s\"", ed.doc.path, ed.doc.disk);
}

static void Ed_Open_f(void) {
    if (ed.ei.Argc() != 2) return Ed_ReplyError("usage: ed_open <map_path>");
    if (!Ed_Open(ed.ei.Argv(1))) return Ed_ReplyError("ed_open: %s", ed.status[0] ? ed.status : "failed");
    Ed_Reply("opened \"%s\"", ed.doc.path);
}

static struct { cstring_t name; void (*func)(void); } const ed_ai_cmds[] = {
    { "ed_info", Ed_Info_f },
    { "ed_list", Ed_List_f },
    { "ed_spawn", Ed_Spawn_f },
    { "ed_doodad", Ed_Doodad_f },
    { "ed_region", Ed_Region_f },
    { "ed_cam_add", Ed_CamAdd_f },
    { "ed_move_obj", Ed_MoveObj_f },
    { "ed_delete_obj", Ed_DeleteObj_f },
    { "ed_unit_prop", Ed_UnitProp_f },
    { "ed_undo", Ed_Undo_f },
    { "ed_redo", Ed_Redo_f },
    { "ed_save", Ed_Save_f },
    { "ed_saveas", Ed_SaveAs_f },
    { "ed_open", Ed_Open_f },
};

void Ed_AIInit(void) {
    FOR_LOOP(i, sizeof(ed_ai_cmds) / sizeof(*ed_ai_cmds)) ed.ei.AddCommand(ed_ai_cmds[i].name, ed_ai_cmds[i].func);
    Ed_ChangesInit();
    Ed_BatchInit();
    Ed_AITerrainInit();
    Ed_AIObjInit();
    Ed_AITrigInit();
    Ed_AIScenInit();
    Ed_AIAtmosInit();
    Ed_AIScatterInit();
    Ed_AITilesetInit();
    Ed_AIBoundsInit();
}

void Ed_AIShutdown(void) {
    Ed_AIBoundsShutdown();
    Ed_AITilesetShutdown();
    Ed_AIScatterShutdown();
    Ed_AIAtmosShutdown();
    Ed_AIScenShutdown();
    Ed_AITrigShutdown();
    Ed_AIObjShutdown();
    Ed_AITerrainShutdown();
    Ed_BatchShutdown();
    Ed_ChangesShutdown();
    FOR_LOOP(i, sizeof(ed_ai_cmds) / sizeof(*ed_ai_cmds)) ed.ei.RemoveCommand(ed_ai_cmds[i].name);
}
