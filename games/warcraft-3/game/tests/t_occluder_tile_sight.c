#ifdef BZ_TESTS
#include "t_utils.h"

/* #1614: 1.29.2 shades sight behind every occluder destructable (rocks, columns, gates) by the tree tile walk of
 * #1189: it blocks the one tile holding its origin, whatever its pathing footprint. Rows from occluder-pair.j at
 * noon, Lost Temple translated by (-1536,6400) so the Peasant stands at (64,0) and the grid origin is (0,0). */

static pathTex_t *ots_tex;

/* A destructable with an occluder height and a side x side pathing footprint, as SP_SpawnDestructable builds it. */
static edict_t *ots_occluder(uint32_t class_id, float x, float y, int side) {
    edict_t *ent = G_Spawn();
    ent->class_id = ent->s.class_id = class_id;
    G_BindEntityData(ent);
    G_AddDestructable(ent)->occluder_height = 230;
    ent->s.origin = (vec3_t){ x, y, 0 };
    ent->s.origin2 = (vec2_t){ x, y };
    ent->s.flags |= EF_FOW_BLOCKER;
    ent->s.scale = 1;
    ent->targtype = TARG_DEBRIS;
    ots_tex = gi.MemAlloc(sizeof(*ots_tex) + (size_t)(side * side) * sizeof(color32_t));
    ots_tex->width = ots_tex->height = side;
    FOR_LOOP(i, side * side) ots_tex->map[i] = COLOR32_WHITE;
    ent->pathtex = ots_tex;
    ent->health.value = ent->health.max_value = 500;
    gi.LinkEntity(ent);
    return ent;
}

static void ots_setup(void) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    edict_t *scout = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 64, 0);
    scout->s.player = 0;
    scout->health.value = scout->health.max_value = 220;
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 800;
}

static void ots_teardown(void) {
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].pathtex == ots_tex) g_edicts[i].pathtex = NULL;
    gi.MemFree(ots_tex);
    ots_tex = NULL;
    G_FowShutdown();
}

/* Count the points of the 19x19 grid (64 apart, top-left at (-128,1024)) whose visibility differs from retail's. */
static int ots_mismatches(char const *const *rows) {
    int bad = 0;
    FOR_LOOP(r, 19) {
        FOR_LOOP(c, 19) {
            vec2_t const p = { -128 + c * 64.0f, 1024 - r * 64.0f };
            if (G_FowPointIsVisible(0, &p) != (rows[r][c] == 'X')) {
                fprintf(stderr, "ots: (%g,%g) retail %c\n", p.x, p.y, rows[r][c]);
                bad++;
            }
        }
    }
    return bad;
}

/* Scene 3: a YTlb rock (2x2 footprint) at (1888,-6176) shades only from the tile (2,1), not from its footprint. */
TEST(wc3_occluder_tile_sight, rock_shades_from_the_tile_holding_its_origin) {
    static char const *const noon[] = {
        "...................", "...................", "...................", "XXXXXX.............",
        "XXXXXX.............", "XXXXXXXX...........", "XXXXXXXX...........", "XXXXXXXXXXXX.......",
        "XXXXXXXXXXXX.......", "XXXXXXXXXX.........", "XXXXXXXXXX.........", "XXXXXXXX...........",
        "XXXXXXXX...........", "XXXXXXXX...........", "XXXXXXXX...........", "XXXXXXXXXXXXXXXX...",
        "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...",
    };
    ots_setup();
    ots_occluder(MAKEFOURCC('Y','T','l','b'), 352, 224, 2);
    G_FowUpdate();
    T_EQ(ots_mismatches(noon), 0);
    ots_teardown();
}

/* Scene 6: a Ytlc column (4x4 footprint) on the tile corner (1856,-6080) blocks the tile (2,2) above and right of
 * the corner, the one floor() puts its origin in, and so the whole quadrant behind it. */
TEST(wc3_occluder_tile_sight, column_on_a_corner_shades_from_one_tile) {
    static char const *const noon[] = {
        "...................", "...................", "...................", "XXXXXX.............",
        "XXXXXX.............", "XXXXXX.............", "XXXXXX.............", "XXXXXX.............",
        "XXXXXX.............", "XXXXXX.............", "XXXXXX.............", "XXXXXXXX...........",
        "XXXXXXXX...........", "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...",
        "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...", "XXXXXXXXXXXXXXXX...",
    };
    ots_setup();
    ots_occluder(MAKEFOURCC('Y','t','l','c'), 320, 320, 4);
    G_FowUpdate();
    T_EQ(ots_mismatches(noon), 0);
    ots_teardown();
}
#endif
