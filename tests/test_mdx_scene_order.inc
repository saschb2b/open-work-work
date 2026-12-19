/*
 * test_mdx_scene_order.inc - included by test_mdx_geoset.c. The order of the alpha pass as 1.29.2 draws a world view
 * (#2942, tools/parity/probes/world-layers.py): the blended layers of every model in one list, plane after plane and
 * far to near by the middle of each geoset's own extents, with the particles between them; a blended layer over a solid
 * one of the same material stays with the solid pass.
 */

/* Geosets of one layer each, told apart by their triangle counts: 1, 2, 3... */
typedef struct {
    mdxMaterialLayer_t layers[4];
    mdxMaterial_t mats[4];
    mdxGeoset_t geos[4];
    mdxTexture_t texture;
    uint32_t vao;
    mdxPaletteEntry_t palette;
    mdxNode_t node;
    mdxModel_t model;
} testLayerModel_t;

static void test_layer_model(testLayerModel_t *t, uint32_t count, float const *middles, BLEND_MODE const *modes) {
    *t = (testLayerModel_t){ .vao = 1, .palette = { 0, 1 } };
    FOR_LOOP(i, count) {
        mdxMaterial_t *next = i + 1 < count ? &t->mats[i + 1] : NULL;
        t->layers[i] = (mdxMaterialLayer_t){ .blendMode = modes[i], .staticAlpha = 1, .transformId = UINT32_MAX };
        t->mats[i] = (mdxMaterial_t){ .layers = &t->layers[i], .num_layers = 1, .next = next };
        t->geos[i] = (mdxGeoset_t){ .material = &t->mats[i], .num_triangles = (int)i + 1, .num_texcoordChannels = 1,
            .vaos = &t->vao, .vaos_count = 1, .index = i, .next = next ? &t->geos[i + 1] : NULL,
            .matrixPalette = &t->palette, .num_matrixPalette = 1,
            .default_bounds.box = { { middles[i] - 5, -5, -5 }, { middles[i] + 5, 5, 5 } } };
    }
    t->model = (mdxModel_t){ .materials = t->mats, .geosets = t->geos, .textures = &t->texture, .num_textures = 1 };
    t->model.nodes[0] = &t->node;
}

/* Put the model that adds its layers next at x, its one bone `bone` away from there. */
static void test_layer_place(modelProg_t *shader, float x, float bone) {
    Matrix4_identity(&shader->state.model);
    Matrix4_identity(&node_matrices[0]);
    shader->state.model.v[12] = x;
    node_matrices[0].v[12] = bone;
}

TEST(mdx_geoset, a_world_view_draws_a_planes_layers_far_to_near) {
    static testLayerModel_t t;
    modelProg_t shader = { 0 };
    renderEntity_t entity = { 0 };
    test_layer_model(&t, 3, (float[]){ 40, 0, -40 }, (BLEND_MODE[]){ BLEND_MODE_BLEND, BLEND_MODE_ADD, BLEND_MODE_BLEND });
    test_layer_place(&shader, 0, 0);
    tr.viewDef.rdflags = 0; tr.scene.eye = (vec3_t){ 100, 0, 0 }; mdlx.shader = &shader;
    test_alpha_draw(&entity, &t.model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 3); T_EQ(drawn[1], 2); T_EQ(drawn[2], 1);
    T_FEQ(test_under[0], 140, 0.01f); T_FEQ(test_under[1], 100, 0.01f); T_FEQ(test_under[2], 60, 0.01f);
    /* A UI sprite has no eye: the order of the file within a filter, whatever the extents. */
    tr.viewDef.rdflags = RDF_UI_SPRITE;
    test_alpha_draw(&entity, &t.model);
    T_EQ(drawn[0], 1); T_EQ(drawn[1], 3); T_EQ(drawn[2], 2);
    tr.viewDef.rdflags = 0; tr.scene.eye = (vec3_t){ 0 }; mdlx.shader = NULL;
}

/* Most units' skin: the texture blended over the team colour, or over another solid. 1.29.2 draws it with the solids,
 * so smoke before a unit lies over its skin; we left it for the alpha pass, over that smoke. */
TEST(mdx_geoset, a_blended_layer_over_a_solid_one_draws_with_the_solid_pass) {
    static testLayerModel_t t;
    modelProg_t shader = { 0 };
    renderEntity_t entity = { 0 };
    mdxMaterialLayer_t skin[2];
    test_layer_model(&t, 2, (float[]){ 0, 0 }, (BLEND_MODE[]){ BLEND_MODE_BLEND, BLEND_MODE_ADD });
    skin[0] = skin[1] = t.layers[0];
    t.mats[0].layers = skin; t.mats[0].num_layers = 2;
    test_layer_place(&shader, 0, 0);
    mdlx.shader = &shader;
    FOR_LOOP(i, 2) {
        skin[0].blendMode = i ? BLEND_MODE_ALPHAKEY : BLEND_MODE_NONE;
        tr.render_phase = RENDER_PHASE_SOLID; draw_count = 0;
        MDLX_RenderGeosets(&entity, &t.model);
        T_EQ(draw_count, 2); T_EQ(drawn[0], 1); T_EQ(drawn[1], 1);
        T_ASSERT(strstr(test_blend, "GL_ONE_MINUS_SRC_ALPHA"));
        test_alpha_draw(&entity, &t.model);
        T_EQ(draw_count, 1); T_EQ(drawn[0], 2);
    }
    /* A model of nothing else has no alpha work. */
    t.geos[0].next = NULL; t.mats[0].next = NULL;
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &t.model));
    tr.render_phase = RENDER_PHASE_SOLID; mdlx.shader = NULL;
}

/* Two models whose layers lie between each other's, and emitters between those. We drew model after model with all the
 * particles of their plane under them, so a Banshee's robe hid the smoke before it. */
TEST(mdx_geoset, layers_and_particles_of_different_models_interleave) {
    static testLayerModel_t t;
    modelProg_t shader = { 0 };
    renderEntity_t entity = { 0 };
    test_layer_model(&t, 2, (float[]){ 30, -30 }, (BLEND_MODE[]){ BLEND_MODE_BLEND, BLEND_MODE_BLEND });
    tr.viewDef.rdflags = 0; tr.scene.eye = (vec3_t){ 200, 0, 0 }; mdlx.shader = &shader;
    test_layer_place(&shader, 20, 7); /* layers 150 and 210 from the eye */
    test_alpha_add(&entity, &t.model);
    test_layer_place(&shader, 0, 9); /* 170 and 230 */
    test_alpha_add(&entity, &t.model);
    float const emitters[] = { 250, 200, 170, 10 };
    memcpy(test_emitters, emitters, sizeof(emitters)); test_num_emitters = 4;
    test_alpha_flush();
    uint32_t const order[] = { TEST_PARTICLES, 2, 2, TEST_PARTICLES + 1, TEST_PARTICLES + 2, 1, 1, TEST_PARTICLES + 3 };
    T_EQ(draw_count, 8);
    FOR_LOOP(i, 8) T_EQ(drawn[i], order[i]); /* an emitter as far as a layer lies under it */
    /* Each layer draws with the matrix and the bones its own model had. */
    float const owners[] = { 0, 20, 0, 20 };
    uint32_t const layers[] = { 1, 2, 5, 6 };
    FOR_LOOP(i, 4) {
        T_FEQ(test_at[layers[i] + 1].model, owners[i], 0.001f);
        T_FEQ(test_at[layers[i] + 1].bone, owners[i] ? 7 : 9, 0.001f);
    }
    /* Particles of a higher plane stay for R_DrawParticles; a layer of plane 1 comes after all of plane 0. */
    FOR_LOOP(i, 2) t.mats[i].priority = 1;
    test_layer_place(&shader, 0, 0);
    test_alpha_draw(&entity, &t.model);
    T_EQ(draw_count, 6); FOR_LOOP(i, 4) T_EQ(drawn[i], TEST_PARTICLES + i);
    T_EQ(drawn[4], 2); T_EQ(drawn[5], 1);
    test_num_emitters = 0; tr.scene.eye = (vec3_t){ 0 }; mdlx.shader = NULL;
}

/* A trail lies among the layers as far as its emitter is, plane 0 whatever its material says. */
TEST(mdx_geoset, a_trail_draws_by_its_distance) {
    static testLayerModel_t t;
    static vertex_t verts[6];
    modelProg_t shader = { 0 };
    renderEntity_t entity = { 0 };
    mdxMaterial_t high;
    test_layer_model(&t, 2, (float[]){ 30, -30 }, (BLEND_MODE[]){ BLEND_MODE_BLEND, BLEND_MODE_BLEND });
    high = t.mats[0], high.priority = 1;
    tr.viewDef.rdflags = 0; tr.scene.eye = (vec3_t){ 100, 0, 0 }; mdlx.shader = &shader;
    test_layer_place(&shader, 0, 0);
    test_alpha_add(&entity, &t.model);
    mdxSceneRibbon_t const trail = { .model = &t.model, .material = &high, .verts = verts, .nverts = 6 };
    MDLX_SceneAddRibbon(&trail, 100, true);
    MDLX_SceneAddRibbon(&trail, 500, false);
    test_alpha_flush();
    T_EQ(draw_count, 4); T_EQ(drawn[0], 6); T_EQ(drawn[1], 2); T_EQ(drawn[2], 6); T_EQ(drawn[3], 1);
    tr.scene.eye = (vec3_t){ 0 }; mdlx.shader = NULL;
}

/* Its pivot counts where the file and the model's matrix put it, as a geoset's extents do: the animation that carries
 * the emitter through a layer and out on its other side does not change who covers whom. */
TEST(mdx_geoset, a_bone_does_not_move_a_trail_in_the_order) {
    static testLayerModel_t t;
    static vec3_t pivot = { 10, 0, 0 };
    modelProg_t shader = { 0 };
    renderEntity_t entity = { 0 };
    mdxRibbonEmitter_t ribbon = { 0 };
    test_layer_model(&t, 2, (float[]){ 30, -30 }, (BLEND_MODE[]){ BLEND_MODE_BLEND, BLEND_MODE_BLEND });
    t.model.ribbons = &ribbon; t.model.pivots = &pivot; t.model.num_pivots = 1;
    tr.viewDef.rdflags = 0; tr.scene.eye = (vec3_t){ 100, 0, 0 }; mdlx.shader = &shader;
    FOR_LOOP(i, 3) { /* still, carried nearer than the first layer, carried farther than the second */
        test_layer_place(&shader, 0, i ? (i == 1 ? 60 : -60) : 0);
        test_alpha_add(&entity, &t.model);
        MDLX_RenderRibbonEmitters(&entity, &t.model, &shader.state.model);
        test_alpha_flush();
        T_EQ(draw_count, 3); T_EQ(drawn[0], 2); T_EQ(drawn[1], TEST_TRAIL_VERTS); T_EQ(drawn[2], 1);
        T_FEQ(test_under[1], 90, 0.01f);
    }
    tr.scene.eye = (vec3_t){ 0 }; mdlx.shader = NULL;
}

/* Units in the instance queue sort like the rest: their layers draw together only where nothing lies between them. */
TEST(mdx_instance, a_crowds_blended_layers_draw_far_to_near) {
    static testCrowdModel_t t;
    static testLayerModel_t other;
    static renderEntity_t entities[4];
    static modelProg_t shader;
    renderEntity_t single = { 0 };
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    FOR_LOOP(i, 4) entities[i] = (renderEntity_t){ .model = &t.handle, .origin = { 100.0f * (float)i, 0, 0 },
                                                   .frame = 500, .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = entities, .num_entities = 4, .time = 1000 };
    tr.scene.eye = (vec3_t){ 400, 0, 0 }; tr.render_phase = RENDER_PHASE_ALPHA; mdlx.shader = &shader;
    MDLX_InstanceBegin();
    inst.max_rows = 4; /* GL is mocked: no GL_MAX_TEXTURE_SIZE */
    MDLX_InstanceBegin();
    test_sample_count = 0;
    FOR_LOOP(i, 4) { /* nearest last in the list: 400, 300, 200, 100 from the eye */
        MDLX_SceneNextModel(false);
        T_ASSERT(test_crowd_submit(&entities[i], &t.model));
    }
    test_layer_model(&other, 1, (float[]){ 0 }, (BLEND_MODE[]){ BLEND_MODE_BLEND });
    test_layer_place(&shader, 150, 0); /* 250 from the eye */
    test_alpha_add(&single, &other.model);
    test_emitters[0] = 350; test_num_emitters = 1;
    test_alpha_flush();
    T_EQ(draw_count, 5); T_EQ(drawn[0], 33); T_EQ(drawn[1], TEST_PARTICLES); T_EQ(drawn[2], 33); T_EQ(drawn[3], 1);
    T_EQ(drawn[4], 33); T_EQ(drawn_instances[0], 1); T_EQ(drawn_instances[2], 1); T_EQ(drawn_instances[4], 2);
    /* The records lie in the order they draw in. */
    vec4_t const *records = inst.texels + inst.count - 4 * MDX_INSTANCE_RECORD_TEXELS;
    FOR_LOOP(i, 4) T_FEQ(inst.texels[(uint32_t)records[i * MDX_INSTANCE_RECORD_TEXELS + 1].x].w, 100.0f * (float)i, 0.01f);
    MDLX_InstanceEnd();
    MDLX_InstanceShutdown();
    test_num_emitters = 0; tr.scene.eye = (vec3_t){ 0 }; tr.render_phase = RENDER_PHASE_SOLID; mdlx.shader = NULL;
}
