/*
 * ed_camps.c - the open map's creep camps (ed_camps.h, docs/editor/creep-camps.md). The rule is the game's
 * own (g_minimap_markers.c): Neutral Hostile units that are not buildings, whose positions lie within Units\
 * MiscData.txt's CreepCampPathingCellDistance pathing cells of each other, straight-line and chained, are one camp,
 * and its colour is UI\MiscData.txt's weak, middle or tough camp colour against the sum of its creeps' levels, so the
 * editor shows the camp a player will see on the minimap. The label states the level in numbers too: the colour never
 * carries it alone (the game-design skill's interface.md, readability floor).
 */
#include "ed_camps.h"
#include "ed_drops.h"
#include "ed_names.h"
#include "ed_objprops.h"
#include "ed_view.h"
#include "editor/edp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ED_CAMP_TIERS 3      // weak, middle, tough: UI\MiscData.txt's three camp colours
#define ED_CAMP_PAD 3.0f     // pixels; the viewport label's inset around its text
#define ED_CAMP_LIFT 28.0f   // pixels; how far above its creeps' centre a camp's label sits, clear of their markers
#define ED_CAMP_BACK 200     // alpha; the label's dark backing, so the text reads on bright and dark ground alike

static struct {
    float link;                           /* world units; 0: the data lacks the rule and no camps are formed */
    int32_t middle, tough;                /* the level sums the middle and tough tiers start at */
    struct nk_color color[ED_CAMP_TIERS];
    edCamps_t c;
    struct { uint32_t time, done, count, n; void const *units; } built; /* what the camps were built from */
} edc;

/* A positive number of a section of a data file's INI; 0, logged, when it lacks it. */
static float Ed_CampNumber(stbIniCache_t const *ini, cstring_t file, cstring_t section, cstring_t key) {
    cstring_t const v = Stb_IniCacheFind(ini, section, key);
    float const f = v ? (float)atof(v) : 0.0f;
    if (f <= 0.0f) fprintf(stderr, "editor: %s has no %s in [%s]; no creep camps are shown\n", file, key, section);
    return f;
}

/* The camp rule and the minimap's tiers and colours ("A,R,G,B"); any of them missing leaves the map without camps,
 * logged, as the game then draws no camp marker. */
void Ed_LoadCamps(void) {
    static cstring_t const colors[ED_CAMP_TIERS] = {
        "MinimapWeakCampColor",
        "MinimapMiddleCampColor",
        "MinimapToughCampColor",
    };
    char *units = Ed_ReadText("Units\\MiscData.txt"), *ui = Ed_ReadText("UI\\MiscData.txt");
    stbIniCache_t ui_ini = { 0 }, unit_ini = { 0 };
    bool ok = units && ui && Stb_IniCacheLoadBuffer(&unit_ini, units) && Stb_IniCacheLoadBuffer(&ui_ini, ui);
    float const cells = ok ? Ed_CampNumber(&unit_ini, "Units\\MiscData.txt", "Misc", "CreepCampPathingCellDistance") : 0;
    edc.middle = ok ? (int32_t)Ed_CampNumber(&ui_ini, "UI\\MiscData.txt", "Minimap", "MinimapMiddleCampThreshold") : 0;
    edc.tough = ok ? (int32_t)Ed_CampNumber(&ui_ini, "UI\\MiscData.txt", "Minimap", "MinimapToughCampThreshold") : 0;
    ok = ok && cells > 0 && edc.middle > 0 && edc.tough > 0;
    FOR_LOOP(t, ok ? ED_CAMP_TIERS : 0) {
        cstring_t const v = Stb_IniCacheFind(&ui_ini, "Minimap", colors[t]);
        int a, r, g, b;
        if (v && sscanf(v, "%d,%d,%d,%d", &a, &r, &g, &b) == 4) edc.color[t] = nk_rgba(r, g, b, a);
        else ok = false, fprintf(stderr, "editor: UI\\MiscData.txt has no A,R,G,B %s; no creep camps are shown\n", colors[t]);
    }
    edc.link = ok ? cells * W3_PATH_CELL : 0.0f, edc.built.n = UINT32_MAX; /* new data: the camps are built anew */
    Stb_IniCacheFree(&ui_ini), Stb_IniCacheFree(&unit_ini);
    free(units), free(ui);
}

/* Room for n units in the camps' arrays; false, logged, when memory runs out. */
static bool Ed_CampRoom(uint32_t n) {
    if (n <= edc.c.room) return true;
    uint32_t *members = realloc(edc.c.members, n * sizeof(*members));
    edc.c.members = members ? members : edc.c.members;
    int32_t *of = members ? realloc(edc.c.of, n * sizeof(*of)) : NULL;
    edc.c.of = of ? of : edc.c.of;
    edCamp_t *camps = of ? realloc(edc.c.camps, n * sizeof(*camps)) : NULL;
    edc.c.camps = camps ? camps : edc.c.camps;
    if (!camps) return fprintf(stderr, "editor: out of memory for the creep camps of %u units\n", n), false;
    edc.c.room = n;
    return true;
}

static uint32_t Ed_CampFind(int32_t *parent, uint32_t i) {
    while (parent[i] != (int32_t)i) i = (uint32_t)(parent[i] = parent[parent[i]]);
    return i;
}

/* What one creep adds to its camp: its level (a hero's own, else its type's UnitBalance.slk level, a custom type's
 * base's) and the highest level of the items it drops. */
static void Ed_CampAdd(edCamp_t *c, unitsFile_t const *f, dooUnit_t const *u) {
    edUnitObj_t const *o = Ed_UnitObjOf(u->id);
    w3UnitRow_t const *row = W3_UnitRow(&edu.tables, o && o->base ? o->base : u->id);
    edDropSrc_t const src = { f->subver >= 11 ? u->dropTable : (uint32_t)W3_NO_INDEX, u->drops, ARRAY_COUNT(u->drops) };
    edDrop_t drops[ED_MAX_DROPS];
    w3iItemTable_t const *from;
    c->level += o && o->kind == W3_UK_HERO ? (int32_t)u->level : row ? (int32_t)row->level : 0;
    FOR_LOOP(i, Ed_Drops(&src, drops, &from)) c->drops = MAX(c->drops, Ed_DropLevel(drops[i].id));
    c->pos[0] += u->pos[0], c->pos[1] += u->pos[1];
}

/* A creep: a unit of Neutral Hostile that is no building, as the game's camps take them. */
static bool Ed_IsCreep(dooUnit_t const *u, uint32_t hostile) {
    edUnitObj_t const *o = Ed_UnitObjOf(u->id);
    w3UnitRow_t const *row = W3_UnitRow(&edu.tables, o && o->base ? o->base : u->id);
    return u->player == hostile && (!o || o->kind == W3_UK_UNIT || o->kind == W3_UK_HERO) && !(row && row->building);
}

/* The camps: creeps joined pairwise within the link (union-find), numbered by their first creep, their members
 * gathered camp by camp in the file's order. Built once a frame and again after any edit or undo in it (each
 * changes the history's counts), so the Outliner's rows and the viewport's labels read one answer. */
edCamps_t const *Ed_Camps(void) {
    unitsFile_t const *f = ed.doc.open ? ed.doc.place[LAYER_UNITS] : NULL;
    uint32_t const n = f ? ARRAY_COUNT(f->units) : 0, hostile = W3_NeutralSlot(ed.doc.w3i);
    float const sq = edc.link * edc.link;
    bool const same = edc.built.time == ed.time && edc.built.done == ed.doc.done && edc.built.count == ed.doc.count &&
                      edc.built.n == n && edc.built.units == (void const *)f;
    if (same) return &edc.c;
    edc.built.time = ed.time, edc.built.done = ed.doc.done, edc.built.count = ed.doc.count;
    edc.built.n = n, edc.built.units = f;
    ARRAY_COUNT(edc.c.camps) = 0;
    if (!n || edc.link <= 0 || !Ed_CampRoom(n)) return &edc.c;
    int32_t *parent = (int32_t *)edc.c.members; /* the members' room holds the union-find until they are gathered */
    FOR_LOOP(i, n) parent[i] = Ed_IsCreep(&f->units[i], hostile) ? (int32_t)i : -1;
    FOR_LOOP(i, n) for (uint32_t k = i + 1; k < n && parent[i] >= 0; k++) {
        float const dx = f->units[i].pos[0] - f->units[k].pos[0], dy = f->units[i].pos[1] - f->units[k].pos[1];
        if (parent[k] < 0 || dx * dx + dy * dy > sq) continue;
        uint32_t const a = Ed_CampFind(parent, i), b = Ed_CampFind(parent, k);
        parent[MAX(a, b)] = (int32_t)MIN(a, b); /* the smaller root wins: a camp's root is its first creep */
    }
    FOR_LOOP(i, n) edc.c.of[i] = parent[i] < 0 ? -1 : (int32_t)Ed_CampFind(parent, i);
    FOR_LOOP(i, n) {
        if (edc.c.of[i] < 0) continue;
        uint32_t const root = (uint32_t)edc.c.of[i];
        if (root == i) edc.c.camps[ARRAY_COUNT(edc.c.camps)++] = (edCamp_t){ .drops = -1 };
        edc.c.of[i] = root == i ? (int32_t)ARRAY_COUNT(edc.c.camps) - 1 : edc.c.of[root]; /* a root is its camp's first */
        edCamp_t *c = &edc.c.camps[edc.c.of[i]];
        c->count++, Ed_CampAdd(c, f, &f->units[i]);
    }
    uint32_t at = 0;
    FOR_EACH_ARRAY(edCamp_t, c, edc.c.camps) {
        c->first = at, at += c->count, c->count = 0;
        c->pos[0] /= (float)(at - c->first), c->pos[1] /= (float)(at - c->first);
        c->tier = c->level >= edc.tough ? 2 : c->level >= edc.middle ? 1 : 0;
    }
    FOR_LOOP(i, n) if (edc.c.of[i] >= 0) {
        edCamp_t *c = &edc.c.camps[edc.c.of[i]];
        edc.c.members[c->first + c->count++] = i;
    }
    return &edc.c;
}

/* "Level 7 · Items Dropped: Level 2" in World Editor's words (the Unit palette's level, Unit Properties' page); the
 * drops' part only for a camp that drops an item of a level. */
void Ed_CampLabel(edCamp_t const *c, char out[ED_MAX_STRING]) {
    int const n = snprintf(out, ED_MAX_STRING, "%.*s %d", ED_MAX_STRING / 4, edu.text[U_LEVEL], c->level);
    if (c->drops >= 0 && n > 0 && n < ED_MAX_STRING)
        snprintf(out + n, ED_MAX_STRING - (size_t)n, " \xC2\xB7 %.*s: %.*s %d", ED_MAX_STRING / 4, edo.text[O_TAB_DROPS],
                 ED_MAX_STRING / 4, edu.text[U_LEVEL], c->drops);
}

struct nk_color Ed_CampColor(edCamp_t const *c) { return edc.color[MIN(c->tier, ED_CAMP_TIERS - 1)]; }

/* Each camp's label over its creeps' centre, in its tier's colour on a dark backing, while the units are shown. */
void Ed_DrawCamps(struct nk_command_buffer *out) {
    struct nk_user_font const *font = ed.nk->style.font;
    edCamps_t const *cs = ed.layers[LAYER_UNITS] ? Ed_Camps() : NULL;
    char label[ED_MAX_STRING];
    FOR_LOOP(i, cs ? ARRAY_COUNT(cs->camps) : 0) {
        edCamp_t const *c = &cs->camps[i];
        struct nk_vec2 p;
        if (!Ed_Project(c->pos[0], c->pos[1], ed.re->GetHeightAtPoint(c->pos[0], c->pos[1]), &p)) continue;
        Ed_CampLabel(c, label);
        int const len = (int)strlen(label);
        float const w = font->width(font->userdata, font->height, label, len) + 2 * ED_CAMP_PAD;
        struct nk_rect const r = nk_rect(p.x - w * 0.5f, p.y - ED_CAMP_LIFT, w, font->height + 2 * ED_CAMP_PAD);
        if (r.x + r.w < 0 || r.y + r.h < 0 || r.x > ed.window.width || r.y > ed.window.height) continue;
        nk_fill_rect(out, r, EDP_RADIUS_SM, nk_rgba(0, 0, 0, ED_CAMP_BACK));
        nk_stroke_rect(out, r, EDP_RADIUS_SM, 1.0f, Ed_CampColor(c));
        nk_draw_text(out, nk_rect(r.x + ED_CAMP_PAD, r.y + ED_CAMP_PAD, w, font->height), label, len, font,
                     nk_rgba(0, 0, 0, 0), Ed_CampColor(c));
    }
}
