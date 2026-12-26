/* test_renderer_building_grounds.inc - the ground textures under buildings (games/warcraft-3/renderer/r_ubersplat.c,
 * #3209 and #2975). 1.29.2's times were read off tools/parity/probes/input-ground-fade.j, -2.j and -3.j. Included from
 * test_renderer_game.c. */
static bool grt_seen = true; /* whether the player sees the buildings' places */
static bool grt_point_seen(float x, float y) { (void)x, (void)y; return grt_seen; }

#define R_PointSeen grt_point_seen
#include "../games/warcraft-3/renderer/r_ubersplat.c"
#undef R_PointSeen

#define GRT_SCENE 2 // buildings of the small scenes
#define GRT_SIZE 100 // world units; half the width of both pictures, which only their names tell apart
#define GRT_NONE -1 // what grt_draw gives when no ground is drawn; 0 is one drawn with no opacity

static texture_t grt_pictures[2];
static wc3UberSplatData_t grt_rows[2] = {
    { .name = "HSMA", .dir = "Test", .file = "Hall", .scale = GRT_SIZE, .birth_time = 1, .decay_time = 2,
      .middle_a = 255, .middle_r = 255, .middle_g = 255, .middle_b = 255 },
    { .name = "ESMA", .dir = "Test", .file = "Ancient", .scale = GRT_SIZE, .birth_time = 5, .decay_time = 2,
      .middle_a = 255, .middle_r = 255, .middle_g = 255, .middle_b = 255 },
};

texture_t *R_TestCachedGroundTexture(cstring_t path) {
    return !strcmp(path, "Test\\Hall.blp") ? grt_pictures : !strcmp(path, "Test\\Ancient.blp") ? grt_pictures + 1 : NULL;
}

/* The scene of one test, and what the renderer had before it. */
static struct {
    renderEntity_t ents[GRT_SCENE];
    model_t model; /* not MDX: R_RenderModel returns at once */
    war3map_t map;
    struct render_globals tr;
    __typeof__(ri.CvarString) cvar;
    wc3UberSplatData_t *rows;
    uint32_t row_count;
} grt;

/* Buildings 10 and 11, 1000 apart, on the first picture. */
static void grt_begin(uint32_t buildings) {
    grt.tr = tr, grt.cvar = ri.CvarString, grt.rows = uber_splat_rows, grt.row_count = uber_splat_count;
    uber_splat_rows = grt_rows, uber_splat_count = 2;
    ri.CvarString = test_shadow_cvar, test_shadow_cvar_value = "1";
    FOR_LOOP(i, GRT_SCENE)
        grt.ents[i] = MAKE(renderEntity_t, .number = 10 + i, .model = &grt.model, .origin = { 1000.0f * i, 0, 0 },
                           .splat = grt_pictures, .splatsize = GRT_SIZE);
    tr.world = &grt.map, tr.render_phase = RENDER_PHASE_SOLID;
    tr.viewDef = MAKE(viewDef_t, .entities = grt.ents, .num_entities = buildings, .rdflags = RDF_NOFRUSTUMCULL);
    grt_seen = true;
    R_W3ClearGroundTextures();
}

static void grt_end(void) {
    R_W3ClearGroundTextures();
    tr = grt.tr, ri.CvarString = grt.cvar, uber_splat_rows = grt.rows, uber_splat_count = grt.row_count;
}

/* Draws the grounds of the scene at this moment and gives the opacity of the last one, 0 to 255. test_rings has them all
 * in the order they were drawn. */
static int grt_draw(uint32_t ms) {
    tr.viewDef.time = ms, test_ring_count = 0;
    R_W3DrawGroundTextures();
    return test_ring_count ? test_splat_color.a : GRT_NONE;
}

static cstring_t grt_no_entities(cstring_t name, cstring_t fallback) { return !strcmp(name, "r_entities") ? "0" : fallback; }

/* A building out of the fog and one of the map's start stand on their whole ground from the first moment on. */
TEST(renderer_building_grounds, one_new_to_the_scene_is_whole) {
    grt_begin(1);
    T_EQ(grt_draw(1000), 255);
    T_EQ(grt_draw(1050), 255);
    T_EQ(test_ring_count, 1u);
    T_FEQ(test_rings[0].half, GRT_SIZE, 0);
    grt.ents[0].origin.x = 64; /* SetUnitPosition */
    T_EQ(grt_draw(1100), 255);
    T_EQ(test_ring_count, 1u);
    T_FEQ(test_rings[0].at.x, 64, 0);
    grt_end();
}

/* The game marks the buildings that were just made. The mark lasts a second, so a client that was busy loading the
 * building's model when it was made sees it too, and it says nothing about a ground the client has. */
TEST(renderer_building_grounds, one_just_made_comes_in_birth_time) {
    grt_begin(1);
    grt.ents[0].flags = RF_UBERSPLAT_COMES;
    T_EQ(grt_draw(1000), 0);
    T_EQ(grt_draw(1500), 127);
    T_EQ(grt_draw(1900), 229);
    grt.ents[0].flags = 0;
    T_EQ(grt_draw(1950), 242);
    T_EQ(grt_draw(2000), 255);
    grt.ents[0].flags = RF_UBERSPLAT_COMES;
    T_EQ(grt_draw(9000), 255);
    T_EQ(test_ring_count, 1u);
    grt_end();
}

/* It goes in Decay from the moment the building is gone, hidden or, dead or uprooted, without a ground. */
TEST(renderer_building_grounds, one_goes_in_decay) {
    FOR_LOOP(how, 3) {
        grt_begin(1);
        T_EQ(grt_draw(1000), 255);
        if (how == 0) tr.viewDef.num_entities = 0;
        else if (how == 1) grt.ents[0].flags = RF_HIDDEN;
        else grt.ents[0].splat = NULL, grt.ents[0].splatsize = 0;
        T_EQ(grt_draw(1100), 255);
        T_EQ(grt_draw(2100), 127);
        T_EQ(grt_draw(3090), 1);
        T_EQ(test_ring_count, 1u);
        T_EQ(grt_draw(3100), GRT_NONE);
        T_EQ(grounds.count, 0u);
        grt_end();
    }
}

/* A Town Hall removed 0.5 s after it was made: its ground, half there, took the whole 2 s for the other half. */
TEST(renderer_building_grounds, a_half_come_one_takes_the_whole_decay) {
    grt_begin(1);
    grt.ents[0].flags = RF_UBERSPLAT_COMES;
    grt_draw(100);
    tr.viewDef.num_entities = 0;
    T_EQ(grt_draw(600), 127);
    T_EQ(grt_draw(1600), 63);
    T_EQ(grt_draw(2590), 0);
    T_EQ(test_ring_count, 1u);
    T_EQ(grt_draw(2600), GRT_NONE);
    grt_end();
}

/* An Ancient that uproots and roots elsewhere before the old ground has gone: both are there, each in its place. */
TEST(renderer_building_grounds, an_ancient_leaves_one_and_gets_another) {
    grt_begin(1);
    grt.ents[0].splat = grt_pictures + 1;
    T_EQ(grt_draw(1000), 255);
    grt.ents[0].splat = NULL;
    T_EQ(grt_draw(1100), 255);
    grt.ents[0].origin.x = 500;
    T_EQ(grt_draw(1600), 191);
    T_FEQ(test_rings[0].at.x, 0, 0);
    grt.ents[0].splat = grt_pictures + 1, grt.ents[0].flags = RF_UBERSPLAT_COMES;
    T_EQ(grt_draw(2100), 0);
    T_EQ(test_ring_count, 2u);
    T_EQ(test_rings[0].color.a, 127); T_FEQ(test_rings[0].at.x, 0, 0);
    T_FEQ(test_rings[1].at.x, 500, 0);
    T_EQ(grt_draw(4600), 127); /* its row's BirthTime is 5 s */
    T_EQ(test_ring_count, 1u);
    T_EQ(grt_draw(7100), 255);
    grt_end();
}

/* An upgrade may bring its own ground, or the next building come into the scene under the entity number of the last: the
 * old one goes and the new one comes, in the order they came. */
TEST(renderer_building_grounds, another_picture_under_the_same_number) {
    grt_begin(2);
    grt_draw(1000);
    T_EQ(test_ring_count, 2u);
    T_FEQ(test_rings[0].at.x, 0, 0); T_FEQ(test_rings[1].at.x, 1000, 0);
    grt.ents[0].splat = grt_pictures + 1;
    T_EQ(grt_draw(2000), 0);
    T_EQ(test_ring_count, 3u);
    T_EQ(test_rings[0].color.a, 255); T_FEQ(test_rings[0].at.x, 0, 0);
    T_FEQ(test_rings[1].at.x, 1000, 0);
    T_FEQ(test_rings[2].at.x, 0, 0);
    grt_draw(3000);
    T_EQ(test_rings[0].color.a, 127); T_EQ(test_rings[1].color.a, 255); T_EQ(test_rings[2].color.a, 51);
    grt_draw(4000);
    T_EQ(test_ring_count, 2u);
    T_FEQ(test_rings[0].at.x, 1000, 0); T_FEQ(test_rings[1].at.x, 0, 0);
    grt_end();
}

/* A building that a player remembers goes in the fog, and a picture of it takes its place under another number (WC3's
 * units/last_seen.c, #3249). 1.29.2 draws that place the same to the pixel. Drawn by both, the texture's soft edge was
 * stronger for the two seconds in which the old one faded. */
TEST(renderer_building_grounds, the_picture_a_building_leaves_takes_its_ground_over) {
    static struct { float x; uint32_t flags, rings; } const cases[] = {
        { 0, 0, 2 }, { 300, 0, 3 }, { 0, RF_UBERSPLAT_COMES, 3 }, /* elsewhere, and one that was just made there */
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        grt_begin(2);
        T_EQ(grt_draw(1000), 255);
        grt.ents[0].number = 30, grt.ents[0].origin.x = cases[i].x, grt.ents[0].flags = cases[i].flags;
        grt_draw(1100);
        T_EQ(test_ring_count, cases[i].rings);
        T_FEQ(test_rings[0].at.x, 0, 0); /* it keeps its place in the order */
        T_EQ(test_rings[0].color.a, 255);
        grt_draw(1500);
        T_EQ(test_ring_count, cases[i].rings);
        T_EQ(grt_draw(3200), 255);
        T_EQ(test_ring_count, 2u);
        T_EQ(grounds.count, 2u);
        T_EQ(grounds.slot[10], 0);
        T_EQ(grounds.list[grounds.slot[30] - 1].number, 30u);
        grt_end();
    }
}

/* What became of a building in the fog is there at once when its place comes into sight: the ground of one that is gone,
 * dead or uprooted does not fade any more, and an upgraded one stands on its new ground. In sight all of it takes its time. */
TEST(renderer_building_grounds, what_the_fog_hid_does_not_fade) {
    static struct { uint32_t found; int gone, other; } const cases[] = { { 1100, GRT_NONE, 255 }, { 5000, 248, 1 } };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        grt_begin(1);
        grt_seen = false;
        T_EQ(grt_draw(1000), 255);
        grt_seen = true; /* a snapshot may come later than the fog */
        T_EQ(grt_draw(1050), 255);
        T_EQ(grt_draw(cases[i].found), 255);
        tr.viewDef.num_entities = 0;
        grt_draw(cases[i].found);
        T_EQ(grt_draw(cases[i].found + 50), cases[i].gone);
        grt_end();
        grt_begin(1);
        grt_seen = false;
        T_EQ(grt_draw(1000), 255);
        grt_seen = true;
        grt.ents[0].splat = grt_pictures + 1;
        grt_draw(cases[i].found);
        T_EQ(grt_draw(cases[i].found + 20), cases[i].other);
        T_EQ(test_ring_count, cases[i].gone == GRT_NONE ? 1u : 2u);
        grt_end();
    }
}

/* An Ancient off the screen as it began to uproot had no ground left when the camera came back in the same second. */
TEST(renderer_building_grounds, one_out_of_the_cameras_sight_goes_at_once) {
    mat4_t camera;
    grt_begin(2);
    Matrix4_ortho(&camera, -300.0f, 300.0f, -300.0f, 300.0f, -5000.0f, 5000.0f);
    Frustum_Calculate(&camera, &tr.viewDef.frustum);
    tr.viewDef.rdflags = 0;
    grt_draw(1000);
    T_EQ(test_ring_count, 1u); /* the second stands 1000 to the side */
    grt.ents[0].splat = grt.ents[1].splat = NULL;
    grt_draw(1100);
    tr.viewDef.rdflags = RDF_NOFRUSTUMCULL;
    grt_draw(1200);
    T_EQ(test_ring_count, 1u);
    T_FEQ(test_rings[0].at.x, 0, 0);
    grt_end();
}

/* A picture the table has no row for comes and goes at once, and so do grounds past the ones the renderer keeps. */
TEST(renderer_building_grounds, one_without_a_row_and_one_too_many_go_at_once) {
    uint32_t const many = GROUNDS_FADING_MAX + 8;
    grt_begin(1);
    grt.ents[0].splatsize = 77, grt.ents[0].flags = RF_UBERSPLAT_COMES;
    T_EQ(grt_draw(1100), 255);
    tr.viewDef.num_entities = 0;
    T_EQ(grt_draw(1200), GRT_NONE);
    renderEntity_t *crowd = calloc(many, sizeof(*crowd));
    FOR_LOOP(i, many) crowd[i] = grt.ents[1], crowd[i].number = 20 + i;
    tr.viewDef.entities = crowd, tr.viewDef.num_entities = many;
    T_EQ(grt_draw(2000), 255);
    T_EQ(test_ring_count, many);
    tr.viewDef.num_entities = 0;
    T_EQ(grt_draw(3000), 255);
    T_EQ(test_ring_count, GROUNDS_FADING_MAX);
    T_EQ(grt_draw(5000), GRT_NONE);
    free(crowd);
    grt_end();
}

/* The rows are the map's: with the next one no ground of the last is left. The light's pass and r_entities 0 draw none. */
TEST(renderer_building_grounds, a_new_map_begins_without_any) {
    grt_begin(1);
    T_EQ(grt_draw(1000), 255);
    tr.render_phase = RENDER_PHASE_LIGHTS;
    T_EQ(grt_draw(1000), GRT_NONE);
    tr.render_phase = RENDER_PHASE_SOLID, ri.CvarString = grt_no_entities;
    T_EQ(grt_draw(1000), GRT_NONE);
    ri.CvarString = test_shadow_cvar;
    R_W3ClearEventSplats();
    tr.viewDef.num_entities = 0;
    T_EQ(grt_draw(1050), GRT_NONE);
    grt_end();
}

/* A building's ground texture is ground, and Classic shadows lie on it. Drawn after the batched shadows, it covered the
 * part of its own building's shadow and of every unit shadow on it, so a building's shadow seemed to start at the edge of
 * its ground texture, away from the building. The ground texture draws once, before any shadow, in every mode; the depth
 * pass draws none. */
TEST(renderer_building_grounds, classic_shadows_lie_on_them) {
    texture_t blob = { .width = 4, .height = 4 };
    static struct { cstring_t value; render_phase_t phase; uint32_t ground, shadows; } const cases[] = {
        { "1", RENDER_PHASE_SOLID, 1, 2 }, { "2", RENDER_PHASE_SOLID, 1, 0 }, { "2", RENDER_PHASE_LIGHTS, 0, 0 },
    };
    grt_begin(2);
    grt.ents[0].shadow = grt.ents[1].shadow = &blob;
    grt.ents[0].splat = NULL, grt.ents[0].origin.x = 1064; /* a worker standing on the hall's ground */
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        test_shadow_cvar_value = cases[i].value; tr.render_phase = cases[i].phase;
        test_ground_draw_order = test_last_immediate_splat = test_first_splat_batch = test_immediate_splats = 0;
        test_splat_count = 0;
        R_W3DrawGroundTextures(); /* with the world, before the entities */
        R_DrawEntities();
        T_EQ(test_immediate_splats, cases[i].ground);
        T_EQ(test_splat_count, cases[i].ground + cases[i].shadows);
        if (cases[i].ground && cases[i].shadows) T_ASSERT(test_last_immediate_splat < test_first_splat_batch);
    }
    test_shadow_cvar_value = "1";
    grt_end();
}
