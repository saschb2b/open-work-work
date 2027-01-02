#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_shader.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"

struct render_globals tr;
refImport_t ri;
mdlx_state_t mdlx;
mat4_t node_matrices[MDX_MAX_NODES];
static uint32_t drawn[16], drawn_instances[16], draw_count;
static uint32_t depth_mask_calls, instanced_draw_calls;
static bool test_culling; /* GL_CULL_FACE as the last glEnable/glDisable of it left it */
static char test_blend[64]; /* the arguments of the last glBlendFunc */
static bool test_depth_write; /* the last glDepthMask's argument */
static bool test_unpack_bound; /* a pixel-unpack buffer is bound */
static uint32_t test_unpack_fills, test_buffer_uploads, test_client_uploads; /* texture uploads by where they read */

/* Keep material evaluation and submission intact; capture only the GPU boundary. */
#undef R_Call
static void TestRCall(cstring_t name, cstring_t args) {
    if (!strcmp(name, "glDepthMask")) depth_mask_calls++, test_depth_write = !strcmp(args, "GL_TRUE");
    if (!strcmp(name, "glBlendFunc")) snprintf(test_blend, sizeof(test_blend), "%s", args);
    if (!strcmp(name, "glDrawElementsInstanced")) instanced_draw_calls++;
    if (!strcmp(args, "GL_CULL_FACE")) test_culling = !strcmp(name, "glEnable");
    if (!strncmp(args, "GL_PIXEL_UNPACK_BUFFER", 22)) {
        if (!strcmp(name, "glBindBuffer")) test_unpack_bound = strcmp(args + 22, ", 0") != 0;
        if (!strcmp(name, "glBufferData")) test_unpack_fills++;
    }
    /* A NULL source reads the bound buffer; for glTexImage2D it means no pixels, so no buffer may be bound. */
    if (!strcmp(name, "glTexSubImage2D")) {
        if (test_unpack_bound && strstr(args, "GL_FLOAT, NULL")) test_buffer_uploads++;
        else test_client_uploads++;
    }
    if (!strcmp(name, "glTexImage2D")) T_ASSERT(!test_unpack_bound);
}
#define R_Call(func, ...) TestRCall(#func, #__VA_ARGS__)
#include "games/warcraft-3/renderer/mdx/r_mdx_geoset.c"
#include "games/warcraft-3/renderer/mdx/r_mdx_instance.c"
#include "games/warcraft-3/renderer/mdx/r_mdx_scene.c"

texture_t const *R_FindTextureByID(uint32_t id) { (void)id; return NULL; }
void R_BindTexture(texture_t const *tex, uint32_t unit) { (void)tex; (void)unit; }
texture_t const *R_ArtOf(texture_t const *texture) { return texture; }
void R_SetAlphaKeyState(bool enabled) { (void)enabled; }
texture_t const *R_W3CliffReplacementAt(float x, float y) { (void)x; (void)y; return NULL; }
/* Where the model and its first bone of the last single draw stood, by its place in `drawn`. */
static struct { float model, bone; } test_at[17];
void R_UploadShader(shaderProg_t *prog, void const *state) {
    modelState_t const *model = state;
    if (mdlx.shader && prog == &mdlx.shader->prog && draw_count < sizeof(test_at) / sizeof(*test_at))
        test_at[draw_count].model = model->model.v[12], test_at[draw_count].bone = model->bones[0].v[12];
}
void R_StatsDraw(GLenum mode, uint32_t count, uint32_t instances) {
    (void)mode; T_ASSERT(draw_count < sizeof(drawn) / sizeof(*drawn));
    drawn_instances[draw_count] = instances; drawn[draw_count++] = count;
}
static float test_under[16]; /* the distance the particles were called for before each drawn layer */
/* Emitters of plane 0 far to near, as renderer/r_particles.c orders them; each draws as TEST_PARTICLES plus its place. */
#define TEST_PARTICLES 1000u // a drawn count no test geoset has
static float test_emitters[4];
static uint32_t test_num_emitters, test_next_emitter;
bool R_ParticlesUnder(int32_t priority, float distance) {
    if (draw_count < sizeof(test_under) / sizeof(*test_under)) test_under[draw_count] = distance;
    return test_next_emitter < test_num_emitters && priority >= 0 &&
           (priority > 0 || test_emitters[test_next_emitter] >= distance);
}
void R_DrawParticlesUnder(int32_t priority, float distance) {
    while (R_ParticlesUnder(priority, distance)) drawn[draw_count++] = TEST_PARTICLES + test_next_emitter++;
}
uint32_t R_GetFogOfWarTexture(void) { return 0; }
int MDLX_ShadowMode(void) { return 0; }
void MDLX_SetViewState(modelProg_t *shader) { (void)shader; }
#define MDX_TEST_BOUNDARY_X -5000.0f // world x; the stub's playable edge lies west of every other test's units
/* r_war3map_bounds.c's rule needs a map; the instancing test needs only one model outside and one in. */
float R_W3BoundaryObject(renderEntity_t const *entity) { return entity->origin.x <= MDX_TEST_BOUNDARY_X ? 1.0f : 0.0f; }
void MDLX_SetLighting(modelProg_t *shader, mdxEntityDraw_t const *draw) { (void)shader; T_NULL(draw); }
uint64_t MDLX_SceneLightSet(mat4_t const *transform) { (void)transform; return 0; }
void MDLX_SetLightSet(modelProg_t *shader, uint64_t set) { (void)shader; (void)set; }
#define TEST_TRAIL_VERTS 12u // a strip of two quads; no test geoset has four triangles beside one
/* The trails themselves live in r_mdx_ribbons.c (tested in test-renderer-model). */
uint32_t MDLX_EmitRibbonVertices(mdxModel_t *model, renderEntity_t const *entity, mat4_t const *model_matrix,
                                 mdxRibbonEmitter_t *ribbon, vertex_t *out, uint32_t max) {
    (void)model; (void)entity; (void)model_matrix; (void)ribbon; (void)out; T_ASSERT(max >= TEST_TRAIL_VERTS);
    return TEST_TRAIL_VERTS;
}
mdxMaterial_t *MDLX_MaterialAt(mdxModel_t const *model, uint32_t id) { (void)id; return model->materials; }
void R_ActiveTexture(GLenum unit) { (void)unit; }
void R_DeleteGLTextures(GLsizei count, GLuint const *textures) { (void)count; (void)textures; }
void R_BindGLTexture(GLenum target, GLuint texture) { (void)target; (void)texture; }
static modelProg_t test_instanced_shader;
modelProg_t *R_ModelShaderInstanced(void) { return &test_instanced_shader; }
uint32_t MDLX_SceneIndex(renderEntity_t const *entity) {
    uintptr_t const base = (uintptr_t)tr.viewDef.entities, addr = (uintptr_t)entity;
    if (!entity || !base || addr < base || (addr - base) % sizeof(*entity)) return UINT32_MAX;
    return (addr - base) / sizeof(*entity) < tr.viewDef.num_entities ? (uint32_t)((addr - base) / sizeof(*entity))
                                                                       : UINT32_MAX;
}
/* The pose-sample table lives in r_mdx_anim.c (tested in test-renderer-model); this fake keeps its contract:
 * a repeated (model, frame) of a model without a billboarded palette shares the palette recorded for it. */
static struct { mdxModel_t const *model; uint32_t frame, palette; } test_samples[8];
static uint32_t test_sample_count, test_pose_binds, test_pending_sample = UINT32_MAX;
static uint32_t test_sample_binds, test_sample_bound; /* calls, and the frame of the last */
mdxSampleBind_t MDLX_BindPoseSample(mdxPose_t const *pose, uint32_t *palette) {
    test_sample_binds++, test_sample_bound = pose->frame;
    test_pending_sample = UINT32_MAX;
    FOR_LOOP(i, test_sample_count) {
        if (test_samples[i].model == pose->model && test_samples[i].frame == pose->frame &&
            !pose->model->view_palette) {
            *palette = test_samples[i].palette;
            return MDLX_SAMPLE_SHARED;
        }
    }
    test_pose_binds++;
    if (test_sample_count < 8) {
        test_samples[test_sample_count] = (typeof(test_samples[0])){ .model = pose->model, .frame = pose->frame };
        test_pending_sample = test_sample_count++;
    }
    return MDLX_SAMPLE_BOUND;
}
void MDLX_SetPoseSamplePalette(uint32_t palette) {
    if (test_pending_sample != UINT32_MAX) test_samples[test_pending_sample].palette = palette;
    test_pending_sample = UINT32_MAX;
}
void MDLX_ReleasePoseSamples(void) { test_sample_count = 0; }
static handle_t test_mem_alloc(long size) { return calloc(1, (size_t)size); }
static void test_mem_free(handle_t mem) { free(mem); }
void MDLX_GetModelKeytrackValue(mdxModel_t const *model, mdxKeyTrack_t const *track, uint32_t time, handle_t out) {
    (void)model; (void)track; (void)time; (void)out; T_ASSERT(false);
}
void MDLX_GetViewKeytrackValue(mdxModel_t const *model, mdxKeyTrack_t const *track, uint32_t time, handle_t out) {
    MDLX_GetModelKeytrackValue(model, track, time, out);
}
void MDLX_GetAnimatedColorTrackValue(mdxModel_t const *model, mdxKeyTrack_t const *track, uint32_t time, vec3_t *out) {
    (void)model; (void)track; (void)time; (void)out; T_ASSERT(false);
}
void MDLX_GetGeosetAnimationStaticColor(mdxGeosetAnim_t const *anim, vec3_t *out) { *out = anim->staticColor; }

/* A model's turn in the alpha pass adds its layers to the scene; the pass's end draws them. */
static void test_alpha_add(renderEntity_t const *entity, mdxModel_t const *model) {
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    tr.render_phase = RENDER_PHASE_ALPHA;
    MDLX_SceneNextModel(false);
    MDLX_RenderGeosets(entity, model);
}
static void test_alpha_flush(void) {
    draw_count = test_next_emitter = 0;
    MDLX_SceneFlush();
    MDLX_SceneShutdown();
}
static void test_alpha_draw(renderEntity_t const *entity, mdxModel_t const *model) {
    test_alpha_add(entity, model);
    test_alpha_flush();
}

TEST(mdx_geoset, alpha_work_classifies_opaque_tinted_blended_and_ribbons) {
    mdxMaterialLayer_t layers[2] = { { .blendMode = BLEND_MODE_NONE },
                                    { .blendMode = BLEND_MODE_ALPHAKEY } };
    mdxMaterial_t first = { .num_layers = 2, .layers = layers }, second = { 0 };
    mdxGeoset_t geoset = { 0 };
    mdxRibbonEmitter_t ribbon = { 0 };
    mdxModel_t model = { .materials = &first, .geosets = &geoset };
    renderEntity_t entity = { 0 };

    T_ASSERT(!MDLX_ModelHasAlphaWork(NULL, &model));
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, NULL));
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint = (color32_t){ .a = 0 }; /* An unset zero tint defaults white. */
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint_valid = true;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint = (color32_t){ .r = 255, .g = 255, .b = 255, .a = 255 };
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint.a = 254; /* Nearly opaque still moves layers to alpha. */
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint_valid = false;
    entity.tint.a = 0;

    first.next = &second;
    second.layers = (mdxMaterialLayer_t[]){ { .blendMode = BLEND_MODE_ADD } };
    second.num_layers = 1;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    second.layers[0].blendMode = BLEND_MODE_MODULATE;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    second.layers[0].blendMode = BLEND_MODE_NONE;
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    first.layers[1].blendMode = BLEND_MODE_BLEND; /* over a solid layer: the solid pass draws both (#2942) */
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    first.layers[0].blendMode = BLEND_MODE_BLEND;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    first.layers[0].blendMode = BLEND_MODE_NONE;
    first.layers[1].blendMode = BLEND_MODE_ALPHAKEY;

    model.ribbons = &ribbon;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    model.ribbons = NULL;
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
}

TEST(mdx_geoset, portal_base_blends_before_additive_texture_at_same_priority) {
    /* ShimmeringPortal has filters 4, 3, 2 in this file order; the final filter-2
     * white disk must be drawn first or it hides the textured planes and cylinder. */
    BLEND_MODE modes[] = { BLEND_MODE_ADDALPHA, BLEND_MODE_ADD, BLEND_MODE_BLEND };
    mdxMaterialLayer_t layers[3]; mdxMaterial_t mats[3]; mdxGeoset_t geos[3];
    mdxTexture_t texture = {0}; modelProg_t shader = {0};
    mdxModel_t model = { .materials = mats, .geosets = geos, .textures = &texture, .num_textures = 1 };
    renderEntity_t entity = {0}; uint32_t vao = 1;
    FOR_LOOP(i, 3) {
        layers[i] = (mdxMaterialLayer_t){ .blendMode = modes[i], .staticAlpha = 1, .transformId = UINT32_MAX };
        mats[i] = (mdxMaterial_t){ .layers = &layers[i], .num_layers = 1, .next = i < 2 ? &mats[i+1] : NULL };
        geos[i] = (mdxGeoset_t){ .materialID = i, .index = i, .num_triangles = i+1, .num_texcoordChannels = 1,
            .vaos = &vao, .vaos_count = 1, .next = i < 2 ? &geos[i+1] : NULL };
    }
    Matrix4_identity(&shader.state.model);
    mdlx.shader = &shader; depth_mask_calls = 0;
    test_alpha_draw(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 3); T_EQ(drawn[1], 2); T_EQ(drawn[2], 1);
    T_EQ(depth_mask_calls, 7); /* Six layer-state calls plus one reset after the pass. */

    /* Authored priority still dominates filter order. Equal filters keep file order. */
    mats[0].priority = -1; layers[1].blendMode = BLEND_MODE_BLEND;
    test_alpha_draw(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 1); T_EQ(drawn[1], 2); T_EQ(drawn[2], 3);
    /* A material's layers keep together in their own order (#2942); the filter of the first places them. */
    mdxMaterialLayer_t mixed[2] = { layers[0], layers[2] };
    mats[0].priority = 0; mats[0].layers = mixed; mats[0].num_layers = 2;
    layers[1].blendMode = BLEND_MODE_ADD;
    test_alpha_draw(&entity, &model);
    T_EQ(draw_count, 4); T_EQ(drawn[0], 3); T_EQ(drawn[1], 2); T_EQ(drawn[2], 1); T_EQ(drawn[3], 1);
    mdlx.shader = NULL;
}

/* A portrait's layers of one plane (#2034): 1.29.2 draws them from the farthest extents' middle to the nearest, whatever
 * their filter modes, a material's own layers in their order and the first of two as far last. */
TEST(mdx_geoset, an_entity_camera_draws_a_planes_layers_far_to_near) {
    float const middles[] = { 40, 0, -40 };
    BLEND_MODE const modes[] = { BLEND_MODE_BLEND, BLEND_MODE_ADD, BLEND_MODE_ADDALPHA };
    mdxMaterialLayer_t layers[3], pair[2]; mdxMaterial_t mats[3]; mdxGeoset_t geos[3];
    mdxTexture_t texture = {0}; modelProg_t shader = {0}; uint32_t vao = 1; renderEntity_t entity = {0};
    mdxModel_t model = { .materials = mats, .geosets = geos, .textures = &texture, .num_textures = 1 };
    FOR_LOOP(i, 3) {
        layers[i] = (mdxMaterialLayer_t){ .blendMode = modes[i], .staticAlpha = 1, .transformId = UINT32_MAX };
        mats[i] = (mdxMaterial_t){ .layers = &layers[i], .num_layers = 1, .next = i < 2 ? &mats[i + 1] : NULL };
        geos[i] = (mdxGeoset_t){ .materialID = i, .index = i, .num_triangles = i + 1, .num_texcoordChannels = 1,
            .vaos = &vao, .vaos_count = 1, .next = i < 2 ? &geos[i + 1] : NULL,
            .default_bounds.box = { { middles[i] - 5, -5, -5 }, { middles[i] + 5, 5, 5 } } };
    }
    Matrix4_identity(&shader.state.model);
    tr.viewDef.rdflags = RDF_USE_ENTITY_CAMERA; tr.scene.eye = (vec3_t){ 100, 0, 0 };
    mdlx.shader = &shader;
    test_alpha_draw(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 3); T_EQ(drawn[1], 2); T_EQ(drawn[2], 1);
    T_FEQ(test_under[0], 140, 0.01f); T_FEQ(test_under[1], 100, 0.01f); T_FEQ(test_under[2], 60, 0.01f);
    /* As far as each other: the first of the file lies on top. */
    FOR_LOOP(i, 3) geos[i].default_bounds.box = (box3_t){ { -5, -5, -5 }, { 5, 5, 5 } };
    test_alpha_draw(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 3); T_EQ(drawn[1], 2); T_EQ(drawn[2], 1);
    /* A material's Additive layer stays under the Blend layer that follows it, and the plane comes before the distance. */
    pair[0] = layers[1]; pair[1] = layers[0]; mats[0].layers = pair; mats[0].num_layers = 2; mats[0].priority = -1;
    test_blend[0] = 0; geos[1].next = NULL;
    test_alpha_draw(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 1); T_EQ(drawn[1], 1); T_EQ(drawn[2], 2);
    geos[0].next = NULL;
    test_alpha_draw(&entity, &model);
    T_ASSERT(strstr(test_blend, "GL_ONE_MINUS_SRC_ALPHA"));
    tr.viewDef.rdflags = 0; tr.scene.eye = (vec3_t){ 0 }; mdlx.shader = NULL;
}

/* A faded portrait (#2943): 1.29.2 showed the green wall through the white square before it, though the square is first
 * in the file and both are solid (portrait-fade.j), and the backdrop and smoke through an invisible Shade's head. We
 * drew the solids first in file order, so the head hid both. A world view sorts them the same way (#2942). */
TEST(mdx_geoset, a_faded_models_solids_draw_far_to_near) {
    float const middles[] = { 40, -40, 0 };
    BLEND_MODE const modes[] = { BLEND_MODE_NONE, BLEND_MODE_ALPHAKEY, BLEND_MODE_BLEND };
    mdxMaterialLayer_t layers[3]; mdxMaterial_t mats[3]; mdxGeoset_t geos[3];
    mdxTexture_t texture = {0}; modelProg_t shader = {0}; uint32_t vao = 1;
    renderEntity_t entity = { .tint = { 255, 255, 255, 128 }, .tint_valid = true };
    mdxModel_t model = { .materials = mats, .geosets = geos, .textures = &texture, .num_textures = 1 };
    FOR_LOOP(i, 3) {
        layers[i] = (mdxMaterialLayer_t){ .blendMode = modes[i], .staticAlpha = 1, .transformId = UINT32_MAX };
        mats[i] = (mdxMaterial_t){ .layers = &layers[i], .num_layers = 1, .next = i < 2 ? &mats[i + 1] : NULL };
        geos[i] = (mdxGeoset_t){ .materialID = i, .index = i, .num_triangles = i + 1, .num_texcoordChannels = 1,
            .vaos = &vao, .vaos_count = 1, .next = i < 2 ? &geos[i + 1] : NULL,
            .default_bounds.box = { { middles[i] - 5, -5, -5 }, { middles[i] + 5, 5, 5 } } };
    }
    Matrix4_identity(&shader.state.model);
    tr.scene.eye = (vec3_t){ 100, 0, 0 }; mdlx.shader = &shader;
    FOR_LOOP(i, 2) {
        tr.viewDef.rdflags = i ? RDF_USE_ENTITY_CAMERA : 0;
        test_alpha_draw(&entity, &model);
        T_EQ(draw_count, 3); T_EQ(drawn[0], 2); T_EQ(drawn[1], 3); T_EQ(drawn[2], 1);
        T_FEQ(test_under[0], 140, 0.01f); T_FEQ(test_under[1], 100, 0.01f); T_FEQ(test_under[2], 60, 0.01f);
    }
    /* An opaque model's solids stay with the solid pass. */
    entity.tint.a = 255;
    test_alpha_draw(&entity, &model);
    T_EQ(draw_count, 1); T_EQ(drawn[0], 3);
    tr.viewDef.rdflags = 0; tr.scene.eye = (vec3_t){ 0 }; mdlx.shader = NULL;
}

/* One model, two geosets: a team-colour layer under an alpha-key texture, and a blended overlay. */
typedef struct {
    mdxMaterialLayer_t opaque[2], blended[1];
    mdxMaterial_t materials[2];
    mdxGeoset_t geosets[2];
    mdxTexture_t textures[2];
    mdxPaletteEntry_t palette[2];
    uint32_t vao;
    mdxModel_t model;
    model_t handle;
    texture_t team[2];
} testCrowdModel_t;

static void test_crowd_model(testCrowdModel_t *t) {
    memset(t, 0, sizeof(*t));
    t->vao = 1;
    t->textures[0] = (mdxTexture_t){ .replaceableID = TEXREPL_TEAMCOLOR };
    t->opaque[0] = (mdxMaterialLayer_t){ .blendMode = BLEND_MODE_NONE, .staticAlpha = 1, .textureId = 0,
                                         .transformId = UINT32_MAX };
    t->opaque[1] = (mdxMaterialLayer_t){ .blendMode = BLEND_MODE_ALPHAKEY, .staticAlpha = 0.5f, .textureId = 1,
                                         .transformId = UINT32_MAX };
    t->blended[0] = (mdxMaterialLayer_t){ .blendMode = BLEND_MODE_BLEND, .staticAlpha = 1, .textureId = 1,
                                          .transformId = UINT32_MAX };
    t->materials[0] = (mdxMaterial_t){ .num_layers = 2, .layers = t->opaque, .next = &t->materials[1] };
    t->materials[1] = (mdxMaterial_t){ .num_layers = 1, .layers = t->blended };
    FOR_LOOP(i, 2) {
        t->palette[i] = (mdxPaletteEntry_t){ -1, 1 };
        t->geosets[i] = (mdxGeoset_t){ .material = &t->materials[i], .num_triangles = 30 + 3 * (int)i,
            .matrixPalette = &t->palette[i], .num_matrixPalette = 1, .vaos = &t->vao, .vaos_count = 1,
            .next = i ? NULL : &t->geosets[1] };
    }
    /* What MDLX_PrepareInstancing (r_mdx_load.c, tested in test-renderer-model) lays out for this model. */
    FOR_LOOP(i, 2) { t->geosets[i].index = (uint32_t)i; t->geosets[i].palette_ofs = (uint32_t)i; }
    t->model = (mdxModel_t){ .geosets = t->geosets, .materials = t->materials, .textures = t->textures,
                             .num_textures = 2, .palette_size = 2, .instanced = true };
    t->handle = (model_t){ .modeltype = ID_MDLX, .mdx = &t->model };
    FOR_LOOP(i, 2) tr.texture[TEX_TEAM_COLOR + i] = &t->team[i];
}

static bool test_crowd_submit(renderEntity_t const *entity, mdxModel_t const *model) {
    mat4_t transform;
    Matrix4_identity(&transform);
    Matrix4_translate(&transform, &entity->origin);
    return MDLX_InstanceSubmit(&MAKE(mdxEntityDraw_t, .scene = entity, .entity = entity, .model = model,
                                     .transform = &transform));
}

/* Three units of one model draw each layer as one instanced draw per texture: team colours split the
 * team-colour layer, the alpha-key layer is one batch. The alpha pass draws the overlay from the poses the
 * solid pass wrote, and identical poses share a palette. */
TEST(mdx_instance, crowd_draws_one_batch_per_layer_and_texture) {
    static testCrowdModel_t t;
    static renderEntity_t entities[3];
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    T_ASSERT(t.model.instanced);
    T_EQ(t.model.palette_size, 2u);
    FOR_LOOP(i, 3) entities[i] = (renderEntity_t){ .model = &t.handle, .origin = { 100.0f * (float)i, 0, 0 },
                                                   .team = i == 2 ? 1 : 0, .frame = 500, .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = entities, .num_entities = 3, .time = 1000 };
    MDLX_InstanceBegin();
    inst.max_rows = 4; /* GL is mocked: no GL_MAX_TEXTURE_SIZE */
    MDLX_InstanceBegin();
    test_sample_count = test_pose_binds = 0;

    tr.render_phase = RENDER_PHASE_SOLID;
    FOR_LOOP(i, 3) T_ASSERT(test_crowd_submit(&entities[i], &t.model));
    T_EQ(test_pose_binds, 1u); /* one sample: the others share its palette */
    T_EQ(MDLX_InstanceStats().instances, 3u);
    T_EQ(MDLX_InstanceStats().shared, 2u);
    T_EQ(MDLX_InstanceStats().records, 6u);
    draw_count = instanced_draw_calls = 0;
    MDLX_InstanceFlush();
    T_EQ(instanced_draw_calls, 3u);
    T_EQ(draw_count, 3u);
    T_EQ(drawn[0], 30u); T_EQ(drawn_instances[0] + drawn_instances[1], 3u); /* team-colour layer, two teams */
    T_EQ(drawn_instances[2], 3u); /* alpha-key layer */
    /* Records follow the batches. The alpha-key layer's alpha carries its 0.5 layer alpha. */
    vec4_t const *records = inst.texels + inst.count - 6 * MDX_INSTANCE_RECORD_TEXELS;
    T_FEQ(records[0].w, 1.0f, 0.0001f);
    T_FEQ(records[3 * MDX_INSTANCE_RECORD_TEXELS].x, 1.0f, 0.0001f);
    T_FEQ(records[3 * MDX_INSTANCE_RECORD_TEXELS].w, 0.5f, 0.0001f);
    T_FEQ(records[1].y, records[3].y, 0.0001f); /* shared palette texel */
    T_ASSERT(records[1].x != records[3].x); /* own matrices */

    tr.render_phase = RENDER_PHASE_ALPHA;
    FOR_LOOP(i, 3) T_ASSERT(test_crowd_submit(&entities[i], &t.model));
    T_EQ(test_pose_binds, 1u);
    T_EQ(MDLX_InstanceStats().reused, 3u);
    instanced_draw_calls = 0;
    test_alpha_flush();
    T_EQ(instanced_draw_calls, 1u);
    T_EQ(drawn[0], 33u); T_EQ(drawn_instances[0], 3u);
    MDLX_InstanceEnd();
    MDLX_InstanceShutdown();
}

/* macOS's GL waits for the GPU when the instance texture is written from client memory, about 2.5 ms a frame. Each
 * pass's texels go through a pixel-unpack buffer, which is unbound again for the uploads of others. */
TEST(mdx_instance, texels_upload_through_an_unpack_buffer) {
    static testCrowdModel_t t;
    static renderEntity_t entity;
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    entity = (renderEntity_t){ .model = &t.handle, .frame = 500, .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = &entity, .num_entities = 1, .time = 1000 };
    MDLX_InstanceBegin();
    inst.max_rows = 4;
    MDLX_InstanceBegin();
    test_sample_count = 0;
    test_unpack_fills = test_buffer_uploads = test_client_uploads = 0;
    draw_count = 0;
    tr.render_phase = RENDER_PHASE_SOLID;
    T_ASSERT(test_crowd_submit(&entity, &t.model));
    MDLX_InstanceFlush();
    T_EQ(test_buffer_uploads, 1u);
    tr.render_phase = RENDER_PHASE_ALPHA;
    T_ASSERT(test_crowd_submit(&entity, &t.model));
    test_alpha_flush();
    T_EQ(test_buffer_uploads, 2u);
    T_EQ(test_unpack_fills, 2u);
    T_EQ(test_client_uploads, 0u);
    T_ASSERT(!test_unpack_bound);
    MDLX_InstanceEnd();
    MDLX_InstanceShutdown();
    tr.render_phase = RENDER_PHASE_SOLID;
}

/* Real-time shadows: the depth pass is the view's first, so it writes each pose and casts the opaque and
 * alpha-key layers in batches; the colour pass draws from the same poses, and the blended overlay casts nothing. */
TEST(mdx_instance, shadow_pass_writes_the_poses_the_colour_pass_reuses) {
    static testCrowdModel_t t;
    static renderEntity_t entities[3];
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    FOR_LOOP(i, 3) entities[i] = (renderEntity_t){ .model = &t.handle, .origin = { 100.0f * (float)i, 0, 0 },
                                                   .frame = 500, .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = entities, .num_entities = 3, .time = 1000 };
    MDLX_InstanceBegin();
    inst.max_rows = 4;
    MDLX_InstanceBegin();
    test_sample_count = test_pose_binds = 0;

    tr.render_phase = RENDER_PHASE_LIGHTS;
    FOR_LOOP(i, 3) T_ASSERT(test_crowd_submit(&entities[i], &t.model));
    T_EQ(test_pose_binds, 1u);
    T_EQ(MDLX_InstanceStats().records, 6u); /* team colour and alpha key; the blended geoset casts nothing */
    draw_count = instanced_draw_calls = 0;
    MDLX_InstanceFlush();
    T_EQ(instanced_draw_calls, 2u); /* one team: team-colour layer and alpha-key layer */
    T_EQ(drawn_instances[0] + drawn_instances[1], 6u);

    tr.render_phase = RENDER_PHASE_SOLID;
    FOR_LOOP(i, 3) T_ASSERT(test_crowd_submit(&entities[i], &t.model));
    T_EQ(test_pose_binds, 1u); /* no second evaluation */
    T_EQ(MDLX_InstanceStats().reused, 3u);
    MDLX_InstanceFlush();
    MDLX_InstanceEnd();
    MDLX_InstanceShutdown();
    tr.render_phase = RENDER_PHASE_SOLID;
}

/* Translucent instances, fog-exempt units, draw-local copies, ineligible models and a closed view keep
 * the single-draw path; a full instance texture refuses further units instead of dropping them. */
TEST(mdx_instance, ineligible_entities_and_a_full_texture_draw_one_by_one) {
    static testCrowdModel_t t;
    static renderEntity_t entities[2];
    renderEntity_t copy;
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    FOR_LOOP(i, 2) entities[i] = (renderEntity_t){ .model = &t.handle, .frame = 500, .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = entities, .num_entities = 2, .time = 1000 };
    tr.render_phase = RENDER_PHASE_SOLID;
    T_ASSERT(!test_crowd_submit(&entities[0], &t.model)); /* no view begun */
    MDLX_InstanceBegin();
    inst.max_rows = 4;
    MDLX_InstanceBegin();

    entities[0].tint = (color32_t){ 255, 255, 255, 128 };
    T_ASSERT(!test_crowd_submit(&entities[0], &t.model));
    entities[0].tint = (color32_t){ 255, 0, 0, 255 }; /* opaque tint stays instanced */
    T_ASSERT(test_crowd_submit(&entities[0], &t.model));
    entities[1].flags = RF_NO_FOGOFWAR;
    T_ASSERT(!test_crowd_submit(&entities[1], &t.model));
    entities[1].flags = RF_PORTRAIT_LIGHTING;
    T_ASSERT(!test_crowd_submit(&entities[1], &t.model));
    entities[1].flags = 0;
    copy = entities[1];
    T_ASSERT(!test_crowd_submit(&copy, &t.model));
    t.model.instanced = false;
    T_ASSERT(!test_crowd_submit(&entities[1], &t.model));
    t.model.instanced = true;

    t.model.palette_size = 4 * BZ_INSTANCE_ROW_TEXELS; /* larger than the whole texture */
    T_ASSERT(!test_crowd_submit(&entities[1], &t.model));
    T_EQ(MDLX_InstanceStats().refused, 1u);
    t.model.palette_size = 2;
    MDLX_InstanceEnd();
    T_ASSERT(!test_crowd_submit(&entities[1], &t.model)); /* view ended */
    MDLX_InstanceShutdown();
}

#include "test_mdx_layer_alpha.inc"
#include "test_mdx_fade_depth.inc"
#include "test_mdx_layer_cull.inc"
#include "test_mdx_additive.inc"
#include "test_mdx_instance_boundary.inc"
/* A palette entry of a whole matrix group is the mean of its nodes' matrices, those the model lacks left out (#3144). */
TEST(mdx_geoset, a_group_palette_entry_is_the_mean_of_its_nodes) {
    static mdxNode_t node;
    static mdxModel_t model;
    int bones[] = { 7, 0, 1, 2, 3, 4, 5 }; /* the model has no node 5 */
    mdxPaletteEntry_t entries[] = { { 4, 1 }, { 1, 6 }, { -1, 1 } };
    mdxGeoset_t geo = { .matrices = bones, .num_matrices = 7, .matrixPalette = entries, .num_matrixPalette = 3 };
    mat4_t out[BZ_BONE_PALETTE_MAX];
    FOR_LOOP(i, 5) {
        model.nodes[i] = &node;
        Matrix4_identity(&node_matrices[i]);
        node_matrices[i].v[0] = i == 4 ? 3 : 1;
        node_matrices[i].v[12] = (float)i;
    }
    T_EQ(MDLX_GeosetPalette(&model, &geo, out), 3);
    T_FEQ(out[0].v[0], 3, 0.001f);
    T_FEQ(out[1].v[0], 1.4f, 0.001f);
    T_FEQ(out[1].v[12], 2, 0.001f);
    T_FEQ(out[2].v[0], 1, 0.001f);
    T_FEQ(out[2].v[12], 0, 0.001f);
}

#include "test_mdx_scene_order.inc"
#include "test_mdx_light_groups.inc"
