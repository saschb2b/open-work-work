/* PREM (ParticleEmitter1) model particles: issue #396. Medivh, Druid of the Talon, Ents and every flying unit's
 * death burst emit models (feathers, bones, guts, leaves) through PREM; before the fix nothing was emitted. */
#include "test.h"
#include "renderer/r_local.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"
#include <math.h>
#include <stdlib.h>

enum {
    PREM_TEST_MDLX = MAKEFOURCC('M','D','L','X'),
    PREM_TEST_VERS = MAKEFOURCC('V','E','R','S'),
    PREM_TEST_SEQS = MAKEFOURCC('S','E','Q','S'),
    PREM_TEST_PIVT = MAKEFOURCC('P','I','V','T'),
    PREM_TEST_PREM = MAKEFOURCC('P','R','E','M'),
    PREM_TEST_KPEV = MAKEFOURCC('K','P','E','V'),
};
#define PREM_TEST_RATE 10.0f // particles per second; one particle per 100 ms frame
#define PREM_TEST_SPEED 100.0f // units per second along the emitter's local +Z
#define PREM_TEST_GRAVITY 40.0f // units per second squared, world -Z
#define PREM_TEST_LIFE 1.0f // seconds a particle lives

static void prem_u32(uint8_t **p, uint32_t v) { memcpy(*p, &v, 4); *p += 4; }
static void prem_f32(uint8_t **p, float v) { memcpy(*p, &v, 4); *p += 4; }
static handle_t prem_alloc(long size) { return calloc(1, (size_t)size); }
static void prem_free(handle_t p) { free(p); }

/* A stock-shaped PREM: pivot 10 above the origin, Latitude 0 (straight along local +Z), visible from frame 500. */
static mdxModel_t *prem_load_model(void) {
    static uint8_t blob[2048];
    uint8_t *p = blob;
    uint32_t const node_inc = 96, emitter_inc = 4 + node_inc + 284 + 16 + 16;

    memset(blob, 0, sizeof(blob));
    prem_u32(&p, PREM_TEST_MDLX);
    prem_u32(&p, PREM_TEST_VERS); prem_u32(&p, 4); prem_u32(&p, 800);
    prem_u32(&p, PREM_TEST_SEQS); prem_u32(&p, 132);
    memcpy(p, "Stand", 5); ((uint32_t *)(p + 80))[0] = 0; ((uint32_t *)(p + 80))[1] = 1000; p += 132;
    prem_u32(&p, PREM_TEST_PIVT); prem_u32(&p, 12); prem_f32(&p, 0); prem_f32(&p, 0); prem_f32(&p, 10);
    prem_u32(&p, PREM_TEST_PREM); prem_u32(&p, emitter_inc);
    prem_u32(&p, emitter_inc); prem_u32(&p, node_inc);
    memcpy(p, "SuperSpray04", 12); p += 80;
    prem_u32(&p, 0); prem_u32(&p, 0xFFFFFFFF); prem_u32(&p, MDLXNODE_ParticleEmitter | MDLXNODE_Unshaded_EmitterUsesMdl);
    prem_f32(&p, PREM_TEST_RATE); prem_f32(&p, PREM_TEST_GRAVITY); prem_f32(&p, 2.0f); prem_f32(&p, 0.0f);
    memcpy(p, "SharedModels\\FeatherPurple1.MDL", 31); p += 260;
    prem_f32(&p, PREM_TEST_LIFE); prem_f32(&p, PREM_TEST_SPEED);
    prem_u32(&p, PREM_TEST_KPEV); prem_u32(&p, 2); prem_u32(&p, 0); prem_u32(&p, 0xFFFFFFFF);
    prem_u32(&p, 0); prem_f32(&p, 0.0f); prem_u32(&p, 500); prem_f32(&p, 1.0f);
    ri.MemAlloc = prem_alloc; ri.MemFree = prem_free;
    return R_LoadModelMDLX(blob, (uint32_t)(p - blob), "test.mdx");
}

/* The entity stands at (100, 200, 0) turned 90 degrees about X, so the emitter's local +Z points along world -Y:
 * a particle that rose along world +Z would mean the authored axis was ignored. */
static mat4_t prem_entity_matrix(void) {
    return (mat4_t){ .v = { 1, 0, 0, 0,  0, 0, 1, 0,  0, -1, 0, 0,  100, 200, 0, 1 } };
}

TEST(renderer_prem, model_emitter_spawns_particles_along_its_axis_with_speed_gravity_and_life) {
    static mdxSequence_t child_seq = { .name = "Stand - 1", .interval = { 0, 1067 } };
    static mdxModel_t child_mdx = { .sequences = &child_seq, .num_sequences = 1 };
    static model_t child = { .modeltype = ID_MDLX, .mdx = &child_mdx };
    mdxModel_t *model = prem_load_model();
    mat4_t const matrix = prem_entity_matrix();
    renderEntity_t entity = { .number = 7, .frame = 100, .oldframe = 100, .scale = 1 };
    mat4_t out;

    T_NOT_NULL(model);
    T_NOT_NULL(model->emitters1);
    model->emitters1->particle = &child; model->emitters1->resolved = true; /* no archive in this test */
    MDLX_ClearModelParticles();
    node_matrices[0] = (mat4_t){ .v = { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  0, 0, 0, 1 } };
    tr.render_phase = RENDER_PHASE_SOLID; tr.viewDef.rdflags = 0; tr.particle_cut = 0;
    tr.viewDef.lerpfrac = 1; tr.viewDef.deltaTime = 100; tr.viewDef.time = 1000;

    /* KPEV is 0 before frame 500: hidden emitters emit nothing. */
    MDLX_RenderParticleEmitters(&entity, model, &matrix);
    T_ASSERT(!MDLX_ModelParticleTransform(0, 1000, &out));

    /* Visible: 10 per second over a 100 ms frame is one particle at the emitter's world pivot (100, 190, 0). */
    entity.frame = entity.oldframe = 600;
    MDLX_RenderParticleEmitters(&entity, model, &matrix);
    T_ASSERT(MDLX_ModelParticleTransform(0, 1000, &out));
    T_FEQ(out.v[12], 100, 0.01f); T_FEQ(out.v[13], 190, 0.01f); T_FEQ(out.v[14], 0, 0.01f);
    T_ASSERT(!MDLX_ModelParticleTransform(1, 1000, &out));
    /* The particle model stands upright (world +Z), turned only about Z, at the emitter's scale. */
    T_FEQ(out.v[8], 0, 0.001f); T_FEQ(out.v[9], 0, 0.001f); T_FEQ(out.v[10], 1, 0.001f);

    /* Half a second later: Speed along local +Z (world -Y), Gravity pulling down along world -Z. */
    T_ASSERT(MDLX_ModelParticleTransform(0, 1500, &out));
    T_FEQ(out.v[12], 100, 0.01f);
    T_FEQ(out.v[13], 190 - PREM_TEST_SPEED * 0.5f, 0.01f);
    T_FEQ(out.v[14], -0.5f * PREM_TEST_GRAVITY * 0.25f, 0.01f);

    /* LifeSpan is seconds: the particle is gone after one. */
    T_ASSERT(MDLX_ModelParticleTransform(0, 1999, &out));
    T_ASSERT(!MDLX_ModelParticleTransform(0, 2000, &out));
    MDLX_ClearModelParticles();
    T_ASSERT(!MDLX_ModelParticleTransform(0, 1000, &out));
    model->emitters1->particle = NULL; /* not a registered model: the release must not drop it */
    MDLX_Release(model);
    free(model);
}

TEST(renderer_prem, authored_mdl_paths_name_the_archive_mdx) {
    char path[260];

    T_ASSERT(MDLX_ModelParticlePath("SharedModels\\FeatherPurple1.MDL", path, sizeof(path)));
    T_STREQ(path, "SharedModels\\FeatherPurple1.mdx");
    T_ASSERT(MDLX_ModelParticlePath("SharedModels\\leaves.mdl", path, sizeof(path)));
    T_STREQ(path, "SharedModels\\leaves.mdx");
    T_ASSERT(MDLX_ModelParticlePath("war3mapImported\\Spark.mdx", path, sizeof(path)));
    T_STREQ(path, "war3mapImported\\Spark.mdx");
    /* A texture path is EmitterUsesTGA's billboard, not a model. */
    T_ASSERT(!MDLX_ModelParticlePath("Textures\\Star.tga", path, sizeof(path)));
    T_ASSERT(!MDLX_ModelParticlePath("", path, sizeof(path)));
}

/* Dead units and shore waves that scrolled by (#2945) leave their slots behind. A table full of them must still give
 * every living emitter a slot of its own and keep what it has saved up. */
TEST(renderer_prem, living_emitters_keep_their_accumulators_among_dead_ones) {
    int emitters[3];
    float fallback = 0;

    MDLX_ResetEmitterAccumulators();
    tr.viewDef.rdflags = 0;
    tr.viewDef.time = 1000;
    FOR_LOOP(i, 6000) /* three tables' worth */
        *MDLX_EmitterAccum(&emitters[i % 3], &(renderEntity_t){ .number = i % 4000, .generation = 1 + i }, &fallback) = 0.9f;
    FOR_LOOP(frame, 3) {
        tr.viewDef.time = 2000 + frame * 16;
        FOR_LOOP(i, 900) {
            renderEntity_t const entity = { .number = 1 + i / 3, .generation = 9000 };
            float *accum = MDLX_EmitterAccum(&emitters[i % 3], &entity, &fallback);
            T_FEQ(*accum, frame * 0.25f, 0.001f);
            *accum += 0.25f;
        }
    }
    T_FEQ(fallback, 0, 0.001f);
    MDLX_ResetEmitterAccumulators();
}

/* #2799: two entities sharing one PREM model must keep independent emission accumulators so one entity
 * cannot steal fractional credit from its sibling and fire at 2x rate while the sibling emits nothing. */
TEST(renderer_prem, shared_prem_emitter_keeps_independent_accumulators_per_entity) {
    static mdxSequence_t child_seq = { .name = "Stand - 1", .interval = { 0, 1067 } };
    static mdxModel_t child_mdx = { .sequences = &child_seq, .num_sequences = 1 };
    static model_t child = { .modeltype = ID_MDLX, .mdx = &child_mdx };
    mdxModel_t *model = prem_load_model();
    mat4_t m1, m2, out;
    renderEntity_t e1 = { .number = 10, .generation = 1, .frame = 600, .oldframe = 600, .scale = 1 };
    renderEntity_t e2 = { .number = 11, .generation = 1, .frame = 600, .oldframe = 600, .scale = 1 };
    uint32_t from_e1 = 0, from_e2 = 0;

    T_NOT_NULL(model);
    T_NOT_NULL(model->emitters1);
    model->emitters1->particle = &child; model->emitters1->resolved = true;
    model->emitters1->EmissionRate = 5.0f; /* 0.5 per 100 ms frame: 2 siblings would phase-lock on a shared accum */
    MDLX_ClearModelParticles();
    Matrix4_identity(&node_matrices[0]);
    Matrix4_identity(&m1); m1.v[12] = 100.0f;
    Matrix4_identity(&m2); m2.v[12] = 500.0f;
    tr.render_phase = RENDER_PHASE_SOLID; tr.viewDef.rdflags = 0; tr.particle_cut = 0;
    tr.viewDef.lerpfrac = 1; tr.viewDef.deltaTime = 100; tr.viewDef.time = 1000;

    FOR_LOOP(f, 6) {
        tr.viewDef.time = 1000 + f * 100;
        MDLX_RenderParticleEmitters(&e1, model, &m1);
        MDLX_RenderParticleEmitters(&e2, model, &m2);
    }
    FOR_LOOP(s, 16) {
        if (!MDLX_ModelParticleTransform(s, 1500, &out)) continue;
        if (fabsf(out.v[12] - 100.0f) < 1.0f) from_e1++;
        else if (fabsf(out.v[12] - 500.0f) < 1.0f) from_e2++;
    }
    T_EQ(from_e1, 3u);
    T_EQ(from_e2, 3u);
    MDLX_ClearModelParticles();
    model->emitters1->particle = NULL;
    MDLX_Release(model);
    free(model);
}
