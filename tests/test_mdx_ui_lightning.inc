/*
 * test_mdx_ui_lightning.inc - the shape, size and texture run of lightning bolts (#3165), included by test_mdx_ui.c for
 * its capture of the particle upload. The numbers are 1.29.2's, measured with
 * tools/parity/probes/input-lightning-bolts.j on rows of lightning-bolts.py (docs/games/warcraft-3/lightning.md).
 */
#define LBOLT_EYE 1000.0f // world units; the test camera looks straight down from here
#define LBOLT_THROWS 4000u // frames; enough for a spread within 3 percent

static lightningEffect_t lbolt_bolt(float length) {
    return (lightningEffect_t){ .handle = 3, .effect_id = MAKEFOURCC('C','L','P','B'), .source = { 100, 0, 0 },
        .target = { 100 + length, 0, 0 }, .color = { 255, 255, 255, 255 }, .start_time = 1000 };
}

/* One bolt as the world view draws it at `time`, from a camera above its middle: its vertices, six a segment. */
static uint32_t lbolt_draw(w3lightningart_t *art, lightningEffect_t const *bolt, uint32_t time) {
    vec3_t const eye = tr.scene.eye;
    test_particles_reset();
    tr.viewDef = (viewDef_t){ .time = time, .num_lightning_effects = 1, .lightning_effects = bolt };
    tr.scene.eye = (vec3_t){ (bolt->source.x + bolt->target.x) / 2, 0, LBOLT_EYE };
    art->id = bolt->effect_id, art->file = "bolt", art->texture = particle_textures;
    lightning_rows = art, lightning_count = 1;
    FS_SLKBuildIndex(&lightning_index, lightning_rows, 1, sizeof(*art));
    R_LightningDraw();
    FS_SLKFreeIndex(&lightning_index);
    lightning_rows = NULL, lightning_count = 0;
    tr.scene.eye = eye;
    return pcap.verts;
}

static particleVertex_t const *lbolt_vertex(uint32_t i) {
    return (particleVertex_t const *)(pcap.drawn + i * sizeof(particleVertex_t));
}

static w3lightningart_t lbolt_art(float segment, float width, float noise, float scroll) {
    return (w3lightningart_t){ .avg_seg_len = segment, .width = width, .noise_scale = noise, .texcoord_scale = scroll,
        .r = 255, .g = 255, .b = 255, .a = 255 };
}

/* 110 and 160 units of 100-unit segments made 3, 240 and 260 made 4, 390 made 5 and 700 made 9. Ours rounded up. */
TEST(mdx_ui, a_bolt_has_two_segments_more_than_fit_into_it) {
    static struct { float length, segment; uint32_t want; } const cases[] = {
        { 110, 100, 3 }, { 160, 100, 3 }, { 240, 100, 4 }, { 260, 100, 4 }, { 390, 100, 5 }, { 700, 100, 9 }, { 40, 100, 2 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        w3lightningart_t art = lbolt_art(cases[i].segment, 50, 0, 0);
        lightningEffect_t const bolt = lbolt_bolt(cases[i].length);
        T_EQ(lbolt_draw(&art, &bolt, 1000), cases[i].want * 6);
    }
}

/* Width is the distance to each edge, the ends are points, and the quads of neighbours share their edge. Ours was
 * Width wide in all, as wide at its ends, and of separate quads. */
TEST(mdx_ui, a_bolt_is_a_joined_strip_twice_its_width_that_tapers_to_both_ends) {
    w3lightningart_t art = lbolt_art(100, 50, 0.05f, 0);
    lightningEffect_t const bolt = lbolt_bolt(300);
    uint32_t const verts = lbolt_draw(&art, &bolt, 1000);
    T_EQ(verts, 30); /* five segments: a, b, b', b', a', a with b across from a and ' at the far joint */
    FOR_LOOP(i, verts / 6) {
        vec3_t const a = lbolt_vertex(i * 6)->position, b = lbolt_vertex(i * 6 + 1)->position;
        vec3_t const far_b = lbolt_vertex(i * 6 + 2)->position, far_a = lbolt_vertex(i * 6 + 4)->position;
        T_FEQ(Vector3_distance(&a, &b), i ? 100.0f : 0.0f, 0.01f);
        T_FEQ(Vector3_distance(&far_a, &far_b), i + 1 < verts / 6 ? 100.0f : 0.0f, 0.01f);
        T_EQ(memcmp(&far_b, &lbolt_vertex(i * 6 + 3)->position, sizeof(far_b)), 0);
        T_EQ(memcmp(&a, &lbolt_vertex(i * 6 + 5)->position, sizeof(a)), 0);
        if (!i) continue;
        T_EQ(memcmp(&a, &lbolt_vertex(i * 6 - 2)->position, sizeof(a)), 0);
        T_EQ(memcmp(&b, &lbolt_vertex(i * 6 - 4)->position, sizeof(b)), 0);
    }
    FOR_LOOP(i, verts) T_FEQ(lbolt_vertex(i)->size, 0, 0); /* the shader leaves such a vertex where it is */
    T_FEQ(lbolt_vertex(0)->position.x, 100, 0.01f);
    T_FEQ(lbolt_vertex(verts - 2)->position.x, 400, 0.01f);
}

/* Every joint leaves the line by the same spread on all three axes, 0.22 * NoiseScale * length, and never by more than
 * three times it. The spread of ours followed the width and a sine over the bolt, and had no height. */
TEST(mdx_ui, a_bolt_bends_every_joint_alike_on_every_axis) {
    w3lightningart_t const art = lbolt_art(100, 50, 0.05f, 0);
    lightningEffect_t const bolt = lbolt_bolt(400);
    float sum[7][3] = { { 0 } }, most = 0;
    vec3_t points[16];
    uint32_t count = 0;
    FOR_LOOP(n, LBOLT_THROWS) {
        tr.viewDef = (viewDef_t){ .time = 1000 + n };
        count = R_LightningBuildPoints(&art, &bolt, points, 16);
        FOR_LOOP(i, MIN(count, 7)) {
            float const off[3] = { points[i].x - (100 + 400.0f * i / 6), points[i].y, points[i].z };
            FOR_LOOP(k, 3) sum[i][k] += off[k] * off[k], most = MAX(most, fabsf(off[k]));
        }
    }
    T_EQ(count, 7);
    FOR_LOOP(i, 7) FOR_LOOP(k, 3)
        T_FEQ(sqrtf(sum[i][k] / LBOLT_THROWS), i && i < 6 ? 4.4f : 0.0f, 0.2f); /* 0.22 * 0.05 * 400 */
    T_ASSERT(most > 11 && most <= 13.21f);
}

/* A paused game's bolts go on crackling, so the shape follows the interface's clock; it stood still for 55 ms. */
TEST(mdx_ui, a_bolt_takes_a_new_shape_every_frame_also_in_a_paused_game) {
    w3lightningart_t const art = lbolt_art(100, 50, 0.05f, 0);
    lightningEffect_t const bolt = lbolt_bolt(400);
    vec3_t points[3][16];
    static struct { uint32_t time, ahead; } const frames[] = { { 1100, 0 }, { 1116, 0 }, { 1116, 16 } };
    FOR_LOOP(i, 3) {
        tr.viewDef = (viewDef_t){ .time = frames[i].time, .hud_ahead = frames[i].ahead };
        T_EQ(R_LightningBuildPoints(&art, &bolt, points[i], 16), 7);
        if (i) T_ASSERT(memcmp(points[i], points[i - 1], 7 * sizeof(vec3_t)) != 0);
    }
}

/* The texture lies on the bolt once, however long it is, and runs one bolt length on in TexCoordScale seconds, back for
 * a negative one and not at all for 0. Ours repeated it along the bolt and let negative rows stand still. */
TEST(mdx_ui, a_bolts_texture_covers_it_once_and_runs_in_texcoord_scale_seconds) {
    static struct { float length, scroll; uint32_t age; float want; } const cases[] = {
        { 300, 0.5f, 0, 0 }, { 300, 0.5f, 125, -0.25f }, { 900, 0.5f, 625, -0.25f }, { 300, -0.8f, 200, 0.25f }, { 300, 0, 700, 0 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        w3lightningart_t art = lbolt_art(100, 50, 0.05f, cases[i].scroll);
        lightningEffect_t const bolt = lbolt_bolt(cases[i].length);
        uint32_t const verts = lbolt_draw(&art, &bolt, 1000 + cases[i].age);
        T_FEQ(lbolt_vertex(0)->uv[0], cases[i].want, 0.001f);
        T_FEQ(lbolt_vertex(verts - 2)->uv[0], cases[i].want + 1, 0.001f);
        T_FEQ(lbolt_vertex(7)->uv[0], cases[i].want + 6.0f / verts, 0.001f);
        T_FEQ(lbolt_vertex(0)->uv[1], 0.5f, 0); T_FEQ(lbolt_vertex(verts - 2)->uv[1], 0.5f, 0); /* straight into the tips */
        /* The bolt runs east under a camera that looks down: the texture's top edge lies on its north side. */
        T_FEQ(lbolt_vertex(6)->uv[1], lbolt_vertex(6)->position.y > lbolt_vertex(7)->position.y ? 0 : 1, 0);
        T_FEQ(lbolt_vertex(7)->uv[1], 1 - lbolt_vertex(6)->uv[1], 0);
    }
}

/* The server authors a bolt's fade in its alpha (t_lightning_bolts.c); the client faded it once more by its age. */
TEST(mdx_ui, a_bolt_shows_the_colour_it_is_sent_until_its_end) {
    w3lightningart_t art = lbolt_art(100, 50, 0.05f, 0.5f);
    lightningEffect_t bolt = lbolt_bolt(300);
    art.g = 128;
    bolt.end_time = 2000, bolt.color = (color32_t){ 255, 255, 0, 200 };
    T_ASSERT(lbolt_draw(&art, &bolt, 1999) > 0);
    color32_t const color = lbolt_vertex(0)->color;
    T_EQ(color.r, 255); T_EQ(color.g, 128); T_EQ(color.b, 0); T_EQ(color.a, 200);
    T_EQ(lbolt_draw(&art, &bolt, 2000), 0);
}
