#ifdef BZ_TESTS
/*
 * t_move_structure.c — where a script's SetUnitPosition puts a building that stands somewhere, measured in 1.29.2 on a
 * flat map (tools/parity/probes/building-set-position.j, #3143, docs/games/warcraft-3/create-structure-snap.md). It goes
 * by CreateUnit's rule, and the place it leaves is free for it. Ours put it on the exact point, over whatever was there.
 */
#include "test.h"
#include "t_utils.h"
#include "t_create_structure_snap.h"
#include "jass/jass.h"

#define PMV_EPS 0.01f // world units; positions are exact multiples of 32

/* One request: the building's type, where it stands, the asked point and where 1.29.2 put it. */
typedef struct { uint32_t type; float fx, fy, ax, ay, ex, ey; } pmvRow_t;

static cssFix_t pmv_begin(void) {
    cssFix_t f = css_install();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(
        "function pmv_place takes unit u, real x, real y returns nothing\n"
        "  call SetUnitPosition(u, x, y)\n"
        "endfunction\n"
        "function pmv_place_at takes unit u, real x, real y returns nothing\n"
        "  local location at = Location(x, y)\n"
        "  call SetUnitPositionLoc(u, at)\n"
        "  call RemoveLocation(at)\n"
        "endfunction\n"
        "function pmv_place_xy takes unit u, real x, real y returns nothing\n"
        "  call SetUnitX(u, x)\n"
        "  call SetUnitY(u, y)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    return f;
}

static edict_t *pmv_make(uint32_t type, float x, float y) {
    return unit_create(0, type, &MAKE(vec2_t, x, y), 270.0f);
}

static void pmv_call(cstring_t function, edict_t *unit, vec2_t at) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, function));
    jass_pushlighthandle(level.vm, unit, "unit");
    jass_pushnumber(level.vm, at.x);
    jass_pushnumber(level.vm, at.y);
    jass_call(level.vm, 3);
}

#define PMV_STANDS(unit, ex, ey) do { \
    T_FEQ((unit)->s.origin2.x, ex, PMV_EPS); T_FEQ((unit)->s.origin2.y, ey, PMV_EPS); \
} while (0)

/* Whether a building may stand on the cell north-east of the point. */
static bool pmv_open(float x, float y) {
    uint8_t flags = 0;
    return CM_GetPathingFlagsAt(&MAKE(vec2_t, x + 16.0f, y + 16.0f), &flags) && !(flags & WC3_PATH_UNBUILDABLE);
}

static void pmv_rows(pmvRow_t const *rows, uint32_t count) {
    FOR_LOOP(i, count) {
        edict_t *unit = pmv_make(rows[i].type, rows[i].fx, rows[i].fy);
        pmv_call("pmv_place", unit, MAKE(vec2_t, rows[i].ax, rows[i].ay));
        PMV_STANDS(unit, rows[i].ex, rows[i].ey);
        G_FreeEdict(unit), CM_BakeStaticObstacles();
    }
}

TEST(wc3_move_structure, a_script_puts_a_building_on_the_build_grid) {
    static pmvRow_t const rows[] = {
        { CSS_FARM, 0, 0, 1016, -1087, 960, -1024 },
        { CSS_FARM, 0, 0, -1016, 1087, -960, 1024 },
        { CSS_FARM, 0, 0, 700.5f, 740.2f, 640, 704 },
        { CSS_FARM, 0, 0, -735, -801, -704, -768 },
        { CSS_MILL, 32, 32, 1016, -1087, 992, -1056 },
        { CSS_MILL, 32, 32, -1016, 1087, -992, 1056 },
        { CSS_MILL, 32, 32, 700.5f, 740.2f, 672, 736 },
        { CSS_MILL, 32, 32, -735, -801, -736, -800 },
    };
    cssFix_t f = pmv_begin();
    pmv_rows(rows, sizeof(rows) / sizeof(*rows));
    edict_t *farm = pmv_make(CSS_FARM, 0, 0);
    pmv_call("pmv_place_at", farm, MAKE(vec2_t, 1016, -1087));
    PMV_STANDS(farm, 960, -1024);
    /* SetUnitX and SetUnitY put it exactly there. */
    pmv_call("pmv_place_xy", farm, MAKE(vec2_t, 1016, -1087));
    PMV_STANDS(farm, 1016, -1087);
    css_restore(f);
}

/* Another building's cells, or a Footman's circle: the free place round it that CreateUnit takes. */
TEST(wc3_move_structure, a_script_puts_a_building_beside_what_stands_there) {
    static pmvRow_t const farms[] = {
        { CSS_FARM, 0, 0, 640, 640, 576, 512 },
        { CSS_FARM, 0, 0, 704, 640, 768, 576 },
        { CSS_FARM, 0, 0, 768, 640, 768, 640 },
        { CSS_FARM, 0, 0, 832, 640, 832, 640 },
    }, west[] = {
        { CSS_FARM, 0, 0, -640, 640, -704, 512 },
        { CSS_FARM, 0, 0, -640, 704, -576, 768 },
        { CSS_FARM, 0, 0, -640, 768, -640, 768 },
        { CSS_FARM, 0, 0, -640, 832, -640, 832 },
    }, foot[] = {
        { CSS_FARM, 0, 0, -640, -640, -512, -704 },
        { CSS_FARM, 0, 0, -576, -640, -512, -640 },
        { CSS_FARM, 0, 0, -512, -640, -512, -640 },
        { CSS_FARM, 0, 0, -448, -640, -448, -640 },
    };
    cssFix_t f = pmv_begin();
    edict_t *other = pmv_make(CSS_FARM, 640, 640);
    pmv_rows(farms, sizeof(farms) / sizeof(*farms));
    PMV_STANDS(other, 640, 640);
    other = pmv_make(CSS_FARM, -640, 640);
    pmv_rows(west, sizeof(west) / sizeof(*west));
    PMV_STANDS(other, -640, 640);
    other = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -640, -640);
    other->svflags |= SVF_MONSTER, other->collision = 31.0f, other->s.model = 1;
    gi.LinkEntity(other);
    pmv_rows(foot, sizeof(foot) / sizeof(*foot));
    PMV_STANDS(other, -640, -640);
    css_restore(f);
}

/* 1.29.2's Barracks at (640, 640) went to (704, 704) over its own cells and stood still for (672, 672). The cells follow
 * the building, also of one that stays. */
TEST(wc3_move_structure, its_own_place_is_free_for_it) {
    cssFix_t f = pmv_begin();
    edict_t *farm = pmv_make(CSS_FARM, 640, 640);
    T_ASSERT(!pmv_open(576, 576) && !pmv_open(640, 640));
    pmv_call("pmv_place", farm, MAKE(vec2_t, 672, 672));
    PMV_STANDS(farm, 640, 640);
    T_ASSERT(!pmv_open(576, 576) && !pmv_open(640, 640));
    pmv_call("pmv_place", farm, MAKE(vec2_t, 704, 704));
    PMV_STANDS(farm, 704, 704);
    T_ASSERT(pmv_open(576, 576) && !pmv_open(640, 640) && !pmv_open(704, 704));
    css_restore(f);
}

/* A paused and a hidden building too. The hidden one blocks nothing where it is put. */
TEST(wc3_move_structure, a_paused_or_hidden_building_goes_by_the_same_rule) {
    cssFix_t f = pmv_begin();
    edict_t *farm = pmv_make(CSS_FARM, 0, 0);
    G_PauseUnit(farm, true);
    pmv_call("pmv_place", farm, MAKE(vec2_t, 1016, -1087));
    PMV_STANDS(farm, 960, -1024);
    T_ASSERT(!pmv_open(960, -1024));
    farm->s.renderfx |= RF_HIDDEN;
    pmv_call("pmv_place", farm, MAKE(vec2_t, -735, -801));
    PMV_STANDS(farm, -704, -768);
    T_ASSERT(farm->s.renderfx & RF_HIDDEN);
    T_ASSERT(pmv_open(-704, -768) && pmv_open(960, -1024));
    css_restore(f);
}
#endif
