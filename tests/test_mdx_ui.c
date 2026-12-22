#include "test.h"
#include "renderer/r_local.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"

struct render_globals tr;
refImport_t ri;
mat4_t node_matrices[MDX_MAX_NODES];
static viewDef_t drawn;
static uint32_t drawn_frame, drawn_skin_slot;
static float drawn_scale;
static texture_t const *drawn_skin;
static particlePerf_t particle_perf;
void R_ProfileParticles(particlePerf_t const *stats) { particle_perf = *stats; }
static struct {
    uint32_t uploads, draws, verts;
    GLsizeiptr bytes;
    struct { uint8_t *data; GLsizeiptr bytes; } buffers[2]; /* by VAO: the pass's, the standalone sprites' */
    GLuint vao;
    uint8_t *drawn;
    GLuint texture, textures[16];
    GLenum src, dst, sources[16], dests[16];
    GLboolean depth, depths[16];
    bool fogs[16]; /* the program's fogEnable */
    uint32_t first[16], count[16];
    GLenum unit;
    GLuint bound[8], texsets[16][4];
    GLint uvsize;
    GLsizei stride;
    uintptr_t uvoffset;
    uint32_t texbinds, cullgets, cullon, culloff;
    bool culling;
} pcap;
static buffer_t particle_buffers[2] = {{ .vao = 0 }, { .vao = 1 }};
static void test_particle_vao(GLuint vao) { pcap.vao = vao; }
static texture_t particle_textures[2] = {{ .texid = 41 }, { .texid = 42 }};
static void test_particle_upload(GLenum target, GLsizeiptr bytes, void const *data, GLenum usage);
static void test_particle_draw(GLenum mode, GLint first, GLsizei count);
static void test_particle_texture(GLenum target, GLuint texture) {
    (void)target; pcap.texture = texture;
    pcap.texbinds++;
    if (pcap.unit >= GL_TEXTURE0 && pcap.unit < GL_TEXTURE0 + 8) pcap.bound[pcap.unit - GL_TEXTURE0] = texture;
}
static void test_particle_active(GLenum unit) { pcap.unit = unit; }
void R_ActiveTexture(GLenum unit) { test_particle_active(unit); }
void R_BindGLTexture(GLenum target, GLuint texture) { test_particle_texture(target, texture); }
static void test_particle_attrib(GLuint index, GLint size, GLenum type, GLboolean norm, GLsizei stride, void const *data) {
    (void)type; (void)norm;
    if (index == attrib_texcoord) { pcap.uvsize = size; pcap.stride = stride; pcap.uvoffset = (uintptr_t)data; }
}
static void test_particle_blend(GLenum src, GLenum dst) { pcap.src = src; pcap.dst = dst; }
static void test_particle_depth(GLboolean depth) { pcap.depth = depth; }
static GLboolean test_particle_enabled(GLenum cap) {
    if (cap != GL_CULL_FACE) return GL_FALSE;
    pcap.cullgets++; return pcap.culling;
}
static void test_particle_enable(GLenum cap) {
    if (cap == GL_CULL_FACE) { pcap.cullon++; pcap.culling = true; }
}
static void test_particle_disable(GLenum cap) {
    if (cap == GL_CULL_FACE) { pcap.culloff++; pcap.culling = false; }
}
static handle_t calloc_test(long size) { return calloc(1, size); }

/* Capture the actual particle upload/draw boundary; unrelated GPU setup stays headless. */
#undef R_Call
#define R_Call(func, ...) do { \
    if (!strcmp(#func, "glBufferData") || !strcmp(#func, "glDrawArrays") || \
        !strcmp(#func, "glBindTexture") || !strcmp(#func, "glBlendFunc") || !strcmp(#func, "glDepthMask") || \
        !strcmp(#func, "glActiveTexture") || !strcmp(#func, "glVertexAttribPointer") || \
        !strcmp(#func, "glBindVertexArray") || !strcmp(#func, "glEnable") || !strcmp(#func, "glDisable")) \
        func(__VA_ARGS__); \
} while (0)
#define glBufferData test_particle_upload
#define glDrawArrays test_particle_draw
#define glBindTexture test_particle_texture
#define glBlendFunc test_particle_blend
#define glDepthMask test_particle_depth
#define glIsEnabled test_particle_enabled
#define glActiveTexture test_particle_active
#define glVertexAttribPointer test_particle_attrib
#define glBindVertexArray test_particle_vao
#define glEnable test_particle_enable
#define glDisable test_particle_disable
#include "renderer/r_particles.c"
#undef glBufferData
#undef glDrawArrays
#undef glBindTexture
#undef glBlendFunc
#undef glDepthMask
#undef glIsEnabled
#undef glActiveTexture
#undef glVertexAttribPointer
#undef glBindVertexArray
#undef glEnable
#undef glDisable
#undef R_Call
#define R_Call(func, ...) ((void)0)
/* Retain simulation and sprite view setup; replace only GPU/world submission. */
#include "games/warcraft-3/renderer/mdx/r_mdx_render.c"
#include "games/warcraft-3/renderer/r_weather.c"
#include "games/warcraft-3/renderer/r_weather_cells.c"
#include "games/warcraft-3/renderer/r_lightning.c"

void R_RenderView(void) { drawn = tr.viewDef; drawn_frame = tr.viewDef.entities[0].frame; drawn_scale = tr.viewDef.entities[0].scale; drawn_skin = tr.viewDef.entities[0].skin; drawn_skin_slot = tr.viewDef.entities[0].skin_slot; R_UpdateParticles(); }

mdlx_state_t mdlx;
rect_t R_UISceneRect(void) { return (rect_t){0, 0, 0.8f, 0.6f}; }
texture_t *R_AllocateTexture(uint32_t w, uint32_t h) { (void)w; (void)h; return NULL; }
void R_LoadTextureMipLevel(texture_t *tex, texMip_t const *mip) { (void)tex; (void)mip; }
void R_LoadShaderState(shaderLoad_t const *load) { (void)load; }
static texture_t weather_test_texture;
texture_t *R_LoadTexture(cstring_t path) { (void)path; return &weather_test_texture; }
void R_SetTextureWrap(texture_t const *texture, bool wrap_width, bool wrap_height) { (void)texture; (void)wrap_width; (void)wrap_height; }
/* Flat ground unless a weather test tilts it along x. */
static float weather_test_ground_slope;
float R_GetHeightAtPoint(float x, float y) { (void)y; return weather_test_ground_slope * x; }
bool R_MapAssetCandidate(cstring_t asset, string_t candidate, uint32_t candidate_size) { (void)asset; (void)candidate; (void)candidate_size; return false; }
void R_DeleteShader(shaderProg_t *prog) { (void)prog; }
void R_UploadShader(shaderProg_t *prog, void const *state) { (void)prog; (void)state; }
modelProg_t *R_ModelShader(void) { return NULL; }
void R_ReleaseVertexArrayObject(buffer_t *buffer) { (void)buffer; }
/* Alpha key blends what it keeps by its alpha and writes its depth (renderer_shadow_pixels.particles_draw_* has the real one). */
void R_SetAlphaKeyState(bool enabled) {
    if (enabled) pcap.src = GL_SRC_ALPHA, pcap.dst = GL_ONE_MINUS_SRC_ALPHA, pcap.depth = GL_TRUE;
}
uint32_t R_GetFogOfWarTexture(void) { return 13; }
void R_StatsDraw(GLenum mode, uint32_t count, uint32_t instances) { (void)mode; (void)count; (void)instances; }
void MDLX_GetModelKeytrackValue(mdxModel_t const *model, mdxKeyTrack_t const *track, uint32_t time, handle_t out) {
    (void)model; (void)track; (void)time; (void)out; T_ASSERT(false);
}

/* Emulate VBO replacement and range draws so stale offsets or overwritten batches fail without a GL context. */
static void test_particle_upload(GLenum target, GLsizeiptr bytes, void const *data, GLenum usage) {
    T_EQ(target, GL_ARRAY_BUFFER); T_EQ(usage, GL_DYNAMIC_DRAW);
    T_ASSERT(bytes >= 0 && bytes <= sizeof(particles_resources.vertices));
    T_ASSERT(pcap.vao < 2);
    pcap.uploads++; pcap.bytes = pcap.buffers[pcap.vao].bytes = bytes;
    pcap.buffers[pcap.vao].data = realloc(pcap.buffers[pcap.vao].data, MAX(bytes, 1));
    memcpy(pcap.buffers[pcap.vao].data, data, bytes);
}

static void test_particle_draw(GLenum mode, GLint first, GLsizei count) {
    T_EQ(mode, GL_TRIANGLES); T_ASSERT(first >= 0 && count > 0);
    T_ASSERT(!pcap.culling);
    T_ASSERT((first + count) * sizeof(particleVertex_t) <= pcap.buffers[pcap.vao].bytes);
    T_ASSERT(pcap.draws < 16);
    if (pcap.draws >= 16 || first < 0 || count <= 0) return;
    pcap.first[pcap.draws] = first; pcap.count[pcap.draws] = count;
    pcap.textures[pcap.draws] = pcap.texture;
    FOR_LOOP(i, 4) pcap.texsets[pcap.draws][i] = pcap.bound[i ? i + 2 : 0];
    pcap.sources[pcap.draws] = pcap.src; pcap.dests[pcap.draws] = pcap.dst;
    pcap.fogs[pcap.draws] = particles_resources.shader.state.fogEnable;
    pcap.depths[pcap.draws++] = pcap.depth;
    pcap.drawn = realloc(pcap.drawn, (pcap.verts + count) * sizeof(particleVertex_t));
    memcpy(pcap.drawn + pcap.verts * sizeof(particleVertex_t),
           pcap.buffers[pcap.vao].data + first * sizeof(particleVertex_t), count * sizeof(particleVertex_t));
    pcap.verts += count;
}

static void test_particles_reset(void) {
    FOR_LOOP(i, 2) free(pcap.buffers[i].data);
    free(pcap.drawn); memset(&pcap, 0, sizeof(pcap));
    particles_resources.particles = &particle_buffers[0];
    particles_resources.sprites = &particle_buffers[1];
    particles_resources.texture = particle_textures;
    ri.CvarString = NULL; tr.viewDef = (viewDef_t){0};
    R_ClearParticles();
}

TEST(mdx_ui, particles_upload_once_preserving_material_runs_and_vertices) {
    BLEND_MODE const modes[] = {BLEND_MODE_BLEND, BLEND_MODE_BLEND, BLEND_MODE_ADD, BLEND_MODE_ADD,
        BLEND_MODE_ALPHAKEY, BLEND_MODE_MODULATE, BLEND_MODE_ADDALPHA, BLEND_MODE_NONE};
    uint32_t const counts[] = {12, 12, 6, 6, 6, 6};
    GLenum const sources[] = {GL_SRC_ALPHA, GL_SRC_ALPHA, GL_SRC_ALPHA, GL_ZERO, GL_ONE, GL_ONE};
    GLenum const dests[] = {GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_SRC_COLOR, GL_ONE, GL_ZERO};
    test_particles_reset();
    FOR_LOOP(i, 8) { /* spawn order is draw order within a priority: the newest lands on top (#1184) */
        cparticle_t *p = R_SpawnParticle();
        *p = (cparticle_t){ .next = p->next, .texture = particle_textures + (i == 2 || i == 3),
            .blend_mode = modes[i], .org = {i, 2*i, 3*i}, .vel = {4, 0, 0}, .accel = {0, 8, 0},
            .tail = {0, 0, -2}, .quad_right = {1, 0, 0}, .quad_up = {0, 1, 0},
            .color = {{20*i, 60, 90, 200}, {20*i, 60, 90, 200}, {20*i, 60, 90, 200}},
            .size = {4, 4, 4}, .size_value_scale = 2, .size_time_scale = 1,
            .lifespan = 1, .time = 0.25f, .midtime = 128, .columns = 2, .rows = 2 };
    }
    R_DrawParticles();
    T_EQ(pcap.uploads, 1); T_EQ(pcap.draws, 6); T_EQ(pcap.verts, 48);
    uint32_t first = 0;
    FOR_LOOP(i, 6) {
        T_EQ(pcap.first[i], first); T_EQ(pcap.count[i], counts[i]); first += counts[i];
        T_EQ(pcap.textures[i], particle_textures[i == 1].texid);
        T_EQ(pcap.sources[i], sources[i]); T_EQ(pcap.dests[i], dests[i]);
        T_EQ(pcap.depths[i], i == 2 || i == 5);
    }
    particleVertex_t const *vertices = (particleVertex_t const *)pcap.drawn;
    FOR_LOOP(i, 48) {
        particleVertex_t const *v = vertices + i;
        uint32_t n = i / 6;
        uint8_t const axes[6][2] = {{0,0}, {255,0}, {255,255}, {255,255}, {0,255}, {0,0}};
        T_FEQ(v->position.x, n + 1, 0.0001f); T_FEQ(v->position.y, 2*n + 0.25f, 0.0001f);
        T_FEQ(v->position.z, 3*n, 0.0001f); T_FEQ(v->size, 8, 0.0001f);
        T_EQ(v->color.r, 20*n); T_EQ(v->color.g, 60); T_EQ(v->color.b, 90); T_EQ(v->color.a, 200);
        T_FEQ(v->tail.z, -2, 0.0001f); T_FEQ(v->quadRight.x, 1, 0.0001f); T_FEQ(v->quadUp.y, 1, 0.0001f);
        T_EQ(v->axis[0], axes[i % 6][0]); T_EQ(v->axis[1], axes[i % 6][1]);
        T_FEQ(v->uv[0], axes[i % 6][0] ? 1 : 128 / 255.0f, 0.0001f);
        T_FEQ(v->uv[1], axes[i % 6][1] ? 0 : 127 / 255.0f, 0.0001f);
    }
    test_particles_reset();
}

TEST(mdx_ui, particles_expire_before_selecting_first_material_and_skip_empty_uploads) {
    test_particles_reset();
    cparticle_t *live = R_SpawnParticle();
    *live = (cparticle_t){ .next = live->next, .texture = particle_textures, .lifespan = 1, .midtime = 128 };
    cparticle_t *dead = R_SpawnParticle();
    *dead = (cparticle_t){ .next = dead->next, .texture = particle_textures + 1, .lifespan = 0.01f };
    tr.viewDef.deltaTime = 100;
    R_DrawParticles();
    T_EQ(active_particles, live); T_EQ(pcap.uploads, 1); T_EQ(pcap.draws, 1);
    T_EQ(pcap.textures[0], particle_textures[0].texid); T_EQ(pcap.count[0], 6);
    test_particles_reset();
    dead = R_SpawnParticle(); dead->lifespan = 0.01f; dead->time = 0;
    tr.viewDef.deltaTime = 100;
    R_DrawParticles();
    T_NULL(active_particles); T_EQ(pcap.uploads, 0); T_EQ(pcap.draws, 0);
    test_particles_reset();
}

TEST(mdx_ui, full_particle_pool_uses_one_upload_and_standalone_draws_replace_it) {
    test_particles_reset();
    FOR_LOOP(i, MAX_PARTICLES) {
        cparticle_t *p = R_SpawnParticle();
        *p = (cparticle_t){ .next = p->next, .texture = particle_textures + (i < MAX_PARTICLES / 2),
            .lifespan = 1, .midtime = 128, .size = {1, 1, 1}, .blend_mode = BLEND_MODE_BLEND };
    }
    R_DrawParticles();
    T_EQ(pcap.uploads, 1); T_EQ(pcap.draws, 1); T_EQ(pcap.verts, MAX_PARTICLES * 6);
    T_EQ(pcap.bytes, sizeof(particles_resources.vertices)); T_EQ(pcap.count[0], MAX_PARTICLES * 6);
    T_EQ(pcap.texsets[0][0], particle_textures[1].texid); T_EQ(pcap.texsets[0][1], particle_textures[0].texid);
    vec3_t const points[] = {{1, 2, 3}, {2, 2, 3}, {2, 4, 3}};
    R_DrawBillboardSprite(particle_textures, points, 7, COLOR32_WHITE);
    T_EQ(pcap.uploads, 2); T_EQ(pcap.first[1], 0); T_EQ(pcap.count[1], 6);
    ribbonDraw_t const ribbon = { .texture = particle_textures + 1, .points = points, .point_count = 3,
        .half_width = 2, .color = COLOR32_WHITE, .blend_mode = BLEND_MODE_ADD };
    R_DrawRibbon(&ribbon);
    T_EQ(pcap.uploads, 3); T_EQ(pcap.first[2], 0); T_EQ(pcap.count[2], 12);
    T_EQ(pcap.textures[2], particle_textures[1].texid);
    particleVertex_t const *v = (particleVertex_t const *)pcap.drawn + MAX_PARTICLES * 6;
    T_FEQ(v->position.x, 1, 0.0001f); T_FEQ(v->size, 7, 0.0001f);
    T_FEQ(v[6].position.x, 1, 0.0001f); T_FEQ(v[16].position.y, 4, 0.0001f); T_FEQ(v[6].size, 0, 0);
    T_FEQ(Vector3_distance(&v[8].position, &v[10].position), 4, 0.0001f);
    test_particles_reset();
}

/* Alternating textures must retain vertex order while sharing a draw within a blend mode and sampler budget. */
TEST(mdx_ui, particles_batch_interleaved_textures_without_reordering) {
    texture_t const textures[] = {{ .texid = 70 }, { .texid = 71 }, { .texid = 72 }, { .texid = 73 }, { .texid = 74 }};
    uint32_t const order[] = {0, 1, 0, 2, 3, 0, 4, 0, 1, 0, 0};
    uint32_t const slots[] = {0, 1, 0, 2, 3, 0, 0, 1, 2, 0, 0};
    uint32_t const counts[] = {36, 18, 6, 6};
    uint32_t const texsets[4][4] = {{70, 71, 72, 73}, {74, 70, 71, 74}, {70, 70, 70, 70}, {70, 70, 70, 70}};
    test_particles_reset();
    memset(&particle_perf, 0, sizeof(particle_perf));
    pcap.bound[1] = 999;
    FOR_LOOP(i, 11) {
        cparticle_t *p = R_SpawnParticle();
        *p = (cparticle_t){ .next = p->next, .texture = textures + order[i], .org = {i, 0, 0},
            .lifespan = 1, .midtime = 128, .size = {1, 1, 1},
            .blend_mode = i == 9 ? BLEND_MODE_ADD : BLEND_MODE_BLEND };
    }
    R_DrawParticles();
    T_EQ(particle_perf.alive, 11); T_EQ(particle_perf.batches, 4);
    T_EQ(particle_perf.texfull, 1); T_EQ(particle_perf.blends, 2);
    T_EQ(particle_perf.texsum, 9); T_EQ(particle_perf.bytes, 66 * sizeof(particleVertex_t));
    T_EQ(pcap.uploads, 1); T_EQ(pcap.draws, 4); T_EQ(pcap.verts, 66);
    uint32_t first = 0;
    FOR_LOOP(i, 4) {
        T_EQ(pcap.first[i], first); T_EQ(pcap.count[i], counts[i]); first += counts[i];
        FOR_LOOP(j, 4) T_EQ(pcap.texsets[i][j], texsets[i][j]);
        T_EQ(pcap.sources[i], GL_SRC_ALPHA); T_EQ(pcap.dests[i], i == 2 ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    }
    T_EQ(pcap.bound[2], 13); T_EQ(pcap.bound[1], 999);
    particleVertex_t const *vertices = (particleVertex_t const *)pcap.drawn;
    T_EQ(sizeof(vertices[0].uv) / sizeof(float), 3);
    FOR_LOOP(i, 66) {
        T_FEQ(vertices[i].position.x, i / 6, 0.0001f);
        if (sizeof(vertices[0].uv) / sizeof(float) == 3) T_FEQ(vertices[i].uv[2], slots[i / 6], 0.0001f);
    }
    test_particles_reset();
}

TEST(mdx_ui, particle_default_texture_shares_slot_and_standalone_draw_resets_selector) {
    test_particles_reset();
    FOR_LOOP(i, 2) {
        cparticle_t *p = R_SpawnParticle();
        *p = (cparticle_t){ .next = p->next, .texture = i ? NULL : particles_resources.texture,
            .lifespan = 1, .midtime = 128, .blend_mode = BLEND_MODE_BLEND };
    }
    R_DrawParticles();
    T_EQ(pcap.draws, 1); T_EQ(pcap.count[0], 12);
    R_DrawBillboardSprite(particle_textures + 1, &(vec3_t){0}, 3, COLOR32_WHITE);
    T_EQ(pcap.uploads, 2); T_EQ(pcap.draws, 2); T_EQ(pcap.first[1], 0);
    FOR_LOOP(i, 4) T_EQ(pcap.texsets[1][i], particle_textures[1].texid);
    particleVertex_t const *vertices = (particleVertex_t const *)pcap.drawn;
    if (sizeof(vertices[0].uv) / sizeof(float) == 3)
        FOR_LOOP(i, 18) T_FEQ(vertices[i].uv[2], 0, 0.0001f);
    test_particles_reset();
}

/* Other model draws may change bindings between passes; only one uninterrupted particle pass owns the cache. */
TEST(mdx_ui, particle_pass_reuses_bindings_and_restores_culling_before_immediate_sprites) {
    test_particles_reset();
    pcap.culling = true; pcap.bound[1] = 999;
    FOR_LOOP(i, 4) {
        cparticle_t *p = R_SpawnParticle();
        *p = (cparticle_t){ .next = p->next, .texture = particle_textures, .lifespan = 1, .midtime = 128,
            .blend_mode = i % 2 ? BLEND_MODE_BLEND : BLEND_MODE_ADD };
    }
    R_DrawParticles();
    T_EQ(pcap.draws, 4); T_EQ(pcap.texbinds, 5); T_EQ(pcap.cullgets, 1);
    T_EQ(pcap.cullon, 1); T_EQ(pcap.culloff, 1); T_ASSERT(pcap.culling);
    T_EQ(pcap.bound[1], 999); T_EQ(pcap.bound[2], 13);
    /* Deliberately clobber every particle unit as an intervening model/UI pass could. */
    pcap.bound[0] = pcap.bound[3] = pcap.bound[4] = pcap.bound[5] = 888;
    R_DrawParticles();
    T_EQ(pcap.draws, 8); T_EQ(pcap.texbinds, 10); T_EQ(pcap.cullgets, 2);
    FOR_LOOP(i, 4) T_EQ(pcap.texsets[7][i], particle_textures[0].texid);
    pcap.bound[0] = pcap.bound[3] = pcap.bound[4] = pcap.bound[5] = 777;
    R_DrawBillboardSprite(particle_textures + 1, &(vec3_t){0}, 3, COLOR32_WHITE);
    T_EQ(pcap.draws, 9); T_EQ(pcap.texbinds, 15); T_EQ(pcap.cullgets, 3);
    T_EQ(pcap.cullon, 3); T_EQ(pcap.culloff, 3); T_ASSERT(pcap.culling);
    FOR_LOOP(i, 4) T_EQ(pcap.texsets[8][i], particle_textures[1].texid);
    test_particles_reset();
    cparticle_t *p = R_SpawnParticle();
    *p = (cparticle_t){ .next = p->next, .lifespan = 1, .midtime = 128 };
    R_DrawParticles();
    T_EQ(pcap.cullgets, 1); T_EQ(pcap.cullon, 0); T_EQ(pcap.culloff, 0); T_ASSERT(!pcap.culling);
    test_particles_reset();
}

TEST(mdx_ui, particle_sampler_array_keeps_fog_unit_and_eight_attribute_limit) {
    test_particles_reset();
    ri.MemAlloc = calloc_test;
    R_InitParticles();
    T_EQ(pcap.uvsize, 3); T_EQ(pcap.stride, sizeof(particleVertex_t));
    T_EQ(pcap.uvoffset, offsetof(particleVertex_t, uv));
    T_EQ(particles_resources.shader.state.fogOfWar, 2);
    T_EQ(sizeof(particles_resources.shader.state.texture) / sizeof(int), 4);
    if (sizeof(particles_resources.shader.state.texture) / sizeof(int) == 4) {
        int const *units = (int const *)&particles_resources.shader.state.texture;
        T_EQ(units[0], 0); T_EQ(units[1], 3); T_EQ(units[2], 4); T_EQ(units[3], 5);
    }
    FOR_LOOP(i, MAX_SHADER_UNIFORMS)
        if (sd_particle.Uniforms[i].name && !strcmp(sd_particle.Uniforms[i].name, "u_texture"))
            T_EQ(sd_particle.Uniforms[i].count, 4);
    T_EQ(MAX_SHADER_ATTRIBS, 8);
    FOR_LOOP(i, 4) {
        char sampler[64];
        snprintf(sampler, sizeof(sampler), "texture(u_texture[%u], v_texcoord.xy)", i);
        T_NOT_NULL(strstr(sd_particle.FragmentBody, sampler));
    }
    free(particles_resources.particles);
    test_particles_reset();
}

TEST(mdx_ui, particle_uv_curve_uses_start_mid_end_frames) {
    cparticle_t p = {
        .columns = 4, .rows = 2, .lifespan = 1.0f, .midtime = 128,
        .use_uv_curve = true, .uv_start = 1, .uv_mid = 5, .uv_end = 7,
    };
    color32_t uv;

    p.time = 0.0f;
    uv = FX_GetFrame(&p);
    T_EQ(uv.r, 64); T_EQ(uv.g, 127); T_EQ(uv.b, 127); T_EQ(uv.a, 0);

    p.time = BYTE2FLOAT(p.midtime);
    uv = FX_GetFrame(&p);
    T_EQ(uv.r, 64); T_EQ(uv.g, 255); T_EQ(uv.b, 127); T_EQ(uv.a, 128);

    p.time = 1.0f;
    uv = FX_GetFrame(&p);
    T_EQ(uv.r, 192); T_EQ(uv.g, 255); T_EQ(uv.b, 255); T_EQ(uv.a, 128);
}

TEST(mdx_ui, particle_uv_default_still_advances_over_lifetime) {
    cparticle_t p = { .columns = 4, .rows = 1, .lifespan = 1.0f, .time = 0.5f };
    color32_t uv = FX_GetFrame(&p);

    T_EQ(uv.r, 128); T_EQ(uv.g, 255); T_EQ(uv.b, 191); T_EQ(uv.a, 0);
}

TEST(mdx_ui, particle_uv_phases_follow_lifespan_decay_ranges_and_repeats) {
    /* LargeBuildingFire0-shaped 8x8 subrange: 0..30 during [0, 0.35], 31..50 during (0.35, 1.0]. */
    cparticle_t fire = {
        .columns = 8, .rows = 8, .lifespan = 1.0f, .midtime = 90, /* 90/255 ~= 0.3529 */
        .use_uv_phases = true,
        .uv_life_start = 0, .uv_life_end = 30, .uv_life_repeat = 1,
        .uv_decay_start = 31, .uv_decay_end = 50, .uv_decay_repeat = 1,
    };
    fire.time = 0.0f; T_EQ(FX_ParticleFrameIndex(&fire), 0u);
    fire.time = BYTE2FLOAT(fire.midtime); T_EQ(FX_ParticleFrameIndex(&fire), 30u);
    fire.time = 1.0f; T_EQ(FX_ParticleFrameIndex(&fire), 50u); /* never reaches cells 51..63 */

    /* SmallBlastSpinningBoard01-shaped 2x2 repeat: 0..3 repeated 6x during [0, 0.7], then cell 0. */
    cparticle_t spin = {
        .columns = 2, .rows = 2, .lifespan = 1.0f, .midtime = 179,
        .use_uv_phases = true,
        .uv_life_start = 0, .uv_life_end = 3, .uv_life_repeat = 6,
        .uv_decay_start = 0, .uv_decay_end = 0, .uv_decay_repeat = 1,
    };
    spin.time = 0.0f; T_EQ(FX_ParticleFrameIndex(&spin), 0u);
    /* One full cycle of 4 frames spans 1/6 of midtime; 1/4 of a cycle enters cell 1. */
    spin.time = BYTE2FLOAT(spin.midtime) * (1.2f / 24.0f); T_EQ(FX_ParticleFrameIndex(&spin), 1u);
    spin.time = BYTE2FLOAT(spin.midtime) * (4.2f / 24.0f); T_EQ(FX_ParticleFrameIndex(&spin), 0u);
    spin.time = 0.9f; T_EQ(FX_ParticleFrameIndex(&spin), 0u);

    /* Boundary midtime=0 and midtime=255 must not produce NaN in blend curves. */
    uint8_t const vals[3] = { 10, 100, 200 };
    T_ASSERT(isfinite(FX_BlendFloat(vals, 0.0f, 0.0f)));
    T_ASSERT(isfinite(FX_BlendFloat(vals, 1.0f, 1.0f)));
}

TEST(mdx_ui, particle_billboard_top_samples_top_texture_row) {
    particleVertex_t vertices[NUM_PARTICLE_VERTICES];
    vec3_t point = {0};
    color32_t uv = { .r = 0, .g = 255, .b = 255, .a = 0 };
    R_AddParticle(vertices, &point, NULL, NULL, NULL, uv, (color32_t){0}, 1.0f);

    T_EQ(vertices[2].axis[1], 255);
    T_FEQ(vertices[2].uv[1], 0.0f, 0.0001f);
    T_EQ(vertices[0].axis[1], 0);
    T_FEQ(vertices[0].uv[1], 1.0f, 0.0001f);
}

static wc3WeatherEffect_t weather_test_state;
static texture_t weather_test_effect_texture;
/* Terrain corners from (-256,-256) to (256,256): the test rectangle, -100..100, lies in the first 512-unit weather
 * cell (docs/games/warcraft-3/weather.md, Retail Weather Cells), so these tests see one emitter. */
static war3map_t weather_test_world = { .center = { -256.0f, -256.0f }, .width = 5, .height = 5 };

static void weather_test_setup(w3WeatherArt_t const *art) {
    ri.MemAlloc = calloc_test; ri.MemFree = free;
    R_ClearParticles();
    R_WeatherInit();
    weather_rng = 0x7f4a7c15u;
    tr.world = &weather_test_world;
    tr.viewDef = (viewDef_t){ .rdflags = RDF_NOFRUSTUMCULL }; /* the weather tests emit from every cell */
    tr.viewDef.num_weather_effects = 1;
    tr.viewDef.weather_effects = &weather_test_state;
    weather_test_state = (wc3WeatherEffect_t){ .handle = 7, .effect_id = art->id, .enabled = 1,
        .bounds = { .min = {-100, -100}, .max = {100, 100} } };
    weather_effects[0] = (renderWeatherEffect_t){ .inuse = true, .enabled = true,
        .handle = weather_test_state.handle, .effect_id = weather_test_state.effect_id,
        .bounds = weather_test_state.bounds, .art = art, .texture = &weather_test_effect_texture };
}

static void weather_test_step(uint32_t delta_ms) {
    tr.viewDef.deltaTime = delta_ms;
    R_WeatherEmit();
}

static cparticle_t *weather_test_run(w3WeatherArt_t const *art, uint32_t delta_ms, uint32_t count) {
    weather_test_setup(art);
    weather_test_step(delta_ms);
    if (art->head || art->tail) T_EQ(R_CountParticlesForEmitter(weather_test_state.handle), count);
    else T_EQ(active_particles, NULL);
    return active_particles;
}

TEST(mdx_ui, wc3_weather_emits_authored_alpha_and_tail_primitive) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('R','L','l','r'), .emissionRate = 1.0f,
        .lifespan = 1.0f, .particles = 10, .head = false, .tail = true,
        .alphaStart = 150, .rows = 1, .columns = 1, .tailLength = 2.0f,
        .tailUVStart = 3, .tailUVMid = 4, .tailUVEnd = 5, .velocity = 10.0f };
    cparticle_t *p = weather_test_run(&art, 1000, 1);
    T_EQ(p->blend_mode, BLEND_MODE_BLEND);
    T_EQ(p->color[0].a, 150);
    T_EQ(p->uv_start, 3); T_EQ(p->uv_mid, 4); T_EQ(p->uv_end, 5);
    T_ASSERT(p->tail.x != 0 || p->tail.y != 0 || p->tail.z != 0);
}

TEST(mdx_ui, wc3_weather_rejects_authored_row_without_head_or_tail) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f,
        .lifespan = 1.0f, .particles = 10, .head = false, .tail = false };
    (void)weather_test_run(&art, 1000, 0);
    T_NULL(active_particles);
}

TEST(mdx_ui, wc3_weather_head_and_tail_count_as_one_logical_particle) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f,
        .lifespan = 1.0f, .particles = 1, .head = true, .tail = true,
        .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = 10.0f };
    cparticle_t *p = weather_test_run(&art, 1000, 1);

    T_NOT_NULL(p);
    T_NOT_NULL(p->next);
    T_EQ(R_CountParticlesForEmitter(7), 1);
}

TEST(mdx_ui, wc3_weather_particle_cap_recovers_after_particle_expiry) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f,
        .lifespan = 0.05f, .particles = 1, .head = false, .tail = true,
        .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = 10.0f };
    cparticle_t *p = weather_test_run(&art, 1000, 1);

    T_NOT_NULL(p);
    tr.viewDef.deltaTime = 51;
    R_UpdateParticles();
    T_NULL(active_particles);
    tr.viewDef.deltaTime = 1000;
    R_WeatherEmit();
    T_EQ(R_CountParticlesForEmitter(7), 1);
}

TEST(mdx_ui, wc3_weather_uses_authored_per_second_rate_without_aggregate_multiplier) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f,
        .lifespan = 2.0f, .particles = 100, .head = false, .tail = true,
        .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = 10.0f };
    cparticle_t *p = weather_test_run(&art, 1000, 1);

    T_NOT_NULL(p);
    T_NULL(p->next);
}

TEST(mdx_ui, wc3_weather_variation_and_latitude_stay_within_authored_bounds) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f,
        .lifespan = 2.0f, .particles = 10, .head = false, .tail = true,
        .velocity = 10.0f, .variation = 0.2f, .latitude = 30.0f }; /* var is a share of the speed (#3163) */
    cparticle_t *p = weather_test_run(&art, 1000, 1);
    float speed = sqrtf(p->vel.x*p->vel.x + p->vel.y*p->vel.y + p->vel.z*p->vel.z);
    float angle = acosf(p->vel.z / speed) / WEATHER_DEG2RAD;

    T_ASSERT(speed >= 8.0f && speed <= 12.0f);
    T_ASSERT(speed != art.velocity);
    T_ASSERT(angle > 0.0f && angle <= art.latitude);
}

TEST(mdx_ui, wc3_weather_head_and_tail_share_spawn_and_use_independent_uv_curves) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f,
        .lifespan = 2.0f, .particles = 10, .head = true, .tail = true,
        .rows = 4, .columns = 4, .velocity = -10.0f, .tailLength = 2.0f,
        .headUVStart = 1, .headUVMid = 2, .headUVEnd = 3,
        .tailUVStart = 4, .tailUVMid = 5, .tailUVEnd = 6 };
    cparticle_t *tail = weather_test_run(&art, 1000, 1);
    cparticle_t *head = tail->next;

    T_EQ(tail->uv_start, 4); T_EQ(tail->uv_mid, 5); T_EQ(tail->uv_end, 6);
    T_EQ(head->uv_start, 1); T_EQ(head->uv_mid, 2); T_EQ(head->uv_end, 3);
    T_ASSERT(tail->tail.z != 0.0f);
    T_FEQ(head->tail.z, 0.0f, 0.0001f);
    T_FEQ(tail->org.x, head->org.x, 0.0001f);
    T_FEQ(tail->org.y, head->org.y, 0.0001f);
    T_FEQ(tail->org.z, head->org.z, 0.0001f);
    T_FEQ(tail->vel.x, head->vel.x, 0.0001f);
    T_FEQ(tail->vel.y, head->vel.y, 0.0001f);
    T_FEQ(tail->vel.z, head->vel.z, 0.0001f);
    T_FEQ(tail->time, head->time, 0.0001f);
}

TEST(mdx_ui, wc3_weather_accumulates_emission_independently_of_frame_partition) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 2.0f,
        .lifespan = 2.0f, .particles = 10, .head = false, .tail = true };
    uint32_t split_count, single_count;

    weather_test_setup(&art);
    FOR_LOOP(i, 10) weather_test_step(100);
    split_count = R_CountParticlesForEmitter(7);

    weather_test_setup(&art);
    weather_test_step(1000);
    single_count = R_CountParticlesForEmitter(7);
    T_EQ(split_count, 2);
    T_EQ(single_count, split_count);
}

TEST(mdx_ui, wc3_weather_does_not_emit_half_dual_primitive_on_pool_exhaustion) {
    w3WeatherArt_t art = { .id = MAKEFOURCC('T','E','S','T'), .emissionRate = 1.0f,
        .lifespan = 1.0f, .particles = 1, .head = true, .tail = true,
        .rows = 1, .columns = 1, .tailLength = 2.0f, .velocity = 10.0f };
    cparticle_t *p;

    static wc3WeatherEffect_t state;
    static texture_t texture;
    R_ClearParticles();
    R_WeatherInit();
    weather_rng = 0x7f4a7c15u;
    tr.viewDef = (viewDef_t){0};
    tr.viewDef.deltaTime = 1000;
    tr.viewDef.num_weather_effects = 1;
    tr.viewDef.weather_effects = &state;
    state = (wc3WeatherEffect_t){ .handle = 7, .effect_id = art.id, .enabled = 1,
        .bounds = { .min = {-100, -100}, .max = {100, 100} } };
    weather_effects[0] = (renderWeatherEffect_t){ .inuse = true, .enabled = true,
        .handle = state.handle, .effect_id = state.effect_id, .bounds = state.bounds,
        .art = &art, .texture = &texture };
    cl_numparticles = 2;
    R_ClearParticles();
    T_NOT_NULL(R_SpawnParticle());
    tr.viewDef.deltaTime = 1000;
    R_WeatherEmit();
    p = active_particles;
    T_EQ(R_CountParticlesForEmitter(7), 0);
    T_NOT_NULL(p);
    T_NULL(p->next);
    cl_numparticles = MAX_PARTICLES;
}

TEST(mdx_ui, sprite_clock_and_particle_scenes_are_isolated) {
    mdxSequence_t seq = { .name = "Stand", .interval = {833, 2500} };
    mdxParticleEmitter_t emitter = {0};
    mdxModel_t mdx = { .sequences = &seq, .num_sequences = 1, .emitters = &emitter };
    model_t model = { .mdx = &mdx };
    drawSprite_t sprite = { .model = &model, .anim = "#0", .id = &model };
    cparticle_t *world, *ui;
    particleScene_t scene = {0};
    ri.MemAlloc = calloc_test; ri.MemFree = free;
    R_ClearParticles();
    /* R_SpawnParticle leaves time to its caller: a pool slot an earlier test aged kept its time, which failed this
     * test after particles_expire_* (TEST_ORDER=shuffle:36). */
    world = R_SpawnParticle(); world->lifespan = 2; world->time = 0;
    tr.viewDef.time = 1000; tr.viewDef.deltaTime = 20;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn.time, 1000); T_EQ(drawn.deltaTime, 20);
    T_EQ(active_particles, world); T_FEQ(world->time, 0, 0.0001f);
    mdxSprite_t *first = mdx.sprites;
    first->emitters->accumulator = 0.75f;
    sprite.id = &mdx;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_NE(mdx.sprites, first); T_NE(mdx.sprites->emitters, first->emitters);
    T_FEQ(first->emitters->accumulator, 0.75f, 0.0001f);
    T_FEQ(mdx.sprites->emitters->accumulator, 0, 0.0001f);
    cparticle_t *old = R_BeginParticleScene(&scene);
    T_NULL(active_particles);
    ui = R_SpawnParticle(); ui->lifespan = 1; ui->time = 0;
    R_UpdateParticles();
    R_EndParticleScene(&scene, old);
    T_EQ(active_particles, world); T_EQ(scene.active, ui);
    T_FEQ(ui->time, 0.02f, 0.0001f); T_FEQ(world->time, 0, 0.0001f);
    R_ClearParticles();
    world = R_SpawnParticle(); world->lifespan = 2;
    R_ClearParticleScene(&scene);
    T_EQ(active_particles, world);
    MDLX_ReleaseSprites(&mdx);
}

/* Cursor direction changes start a new authored loop without changing scene time. */
TEST(mdx_ui, sprite_animation_epoch) {
    mdxSequence_t seq = { .name = "Scroll Right", .interval = {4833, 5033} };
    mdxModel_t mdx = { .sequences = &seq, .num_sequences = 1 };
    model_t model = { .mdx = &mdx };
    drawSprite_t sprite = { .model = &model, .anim = "#0", .start_time = 1234 };
    tr.viewDef.time = 1234;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn_frame, 4833);
    tr.viewDef.time = 1484;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn_frame, 4883);
    T_EQ(tr.viewDef.time, 1484);
}

/* Another player's cursor is the race's own, only smaller (r_peer_cursor.c); every other sprite leaves its scale at 0. */
TEST(mdx_ui, sprite_scale_is_the_models_size_unless_set) {
    mdxSequence_t seq = { .name = "Normal", .interval = {333, 533} };
    mdxModel_t mdx = { .sequences = &seq, .num_sequences = 1 };
    model_t model = { .mdx = &mdx };
    drawSprite_t sprite = { .model = &model, .anim = "Normal" };
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_FEQ(drawn_scale, 1, 0.0001f);
    sprite.scale = 0.75f;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_FEQ(drawn_scale, 0.75f, 0.0001f);
}

/* Maiev's authored portrait has numbered idle/talk variants, never exact names. */
TEST(mdx_ui, cinematic_portrait_talk_and_idle) {
    mdxSequence_t sequences[] = {
        { .name = "Portrait - 1", .interval = {1667, 3167} },
        { .name = "Portrait Talk - 1", .interval = {5000, 8000} }
    };
    mdxCamera_t camera = {0};
    mdxModel_t mdx = { .sequences = sequences, .num_sequences = 2, .cameras = &camera };
    model_t model = { .mdx = &mdx };
    renderEntity_t entity = {0};
    tr.viewDef.time = 1100;
    T_ASSERT(MDLX_SetEntityAnimationFrame(&model, "Portrait Talk", &entity));
    T_EQ(entity.frame, 6100);
    tr.viewDef.time = 1250;
    MDLX_SetEntityAnimationFrame(&model, "Portrait Talk", &entity);
    T_EQ(entity.frame, 6250);
    MDLX_SetEntityAnimationFrame(&model, "Portrait", &entity);
    T_EQ(entity.frame, 2917);
    /* Sequence order must not make the idle portrait speak. */
    mdxSequence_t tmp = sequences[0]; sequences[0] = sequences[1]; sequences[1] = tmp;
    MDLX_SetEntityAnimationFrame(&model, "Portrait", &entity);
    T_EQ(entity.frame, 2917);
}

TEST(mdx_ui, huntress_lowercase_portrait_and_idle_only_model) {
    mdxSequence_t sequences[] = {
        { .name = "portrait", .interval = {25400, 26667} },
        { .name = "portrait talk", .interval = {28000, 30667} }
    };
    mdxCamera_t camera = {0};
    mdxModel_t mdx = { .sequences = sequences, .num_sequences = 2, .cameras = &camera };
    model_t model = { .mdx = &mdx };
    renderEntity_t entity = {0};
    tr.viewDef.time = 700;
    MDLX_SetEntityAnimationFrame(&model, "Portrait Talk", &entity);
    T_EQ(entity.frame, 28700);
    MDLX_SetEntityAnimationFrame(&model, "Portrait", &entity);
    T_EQ(entity.frame, 26100);
    mdx.num_sequences = 1;
    MDLX_SetEntityAnimationFrame(&model, "Portrait Talk", &entity);
    T_EQ(entity.frame, 26100);
}

TEST(mdx_ui, nonlooping_sprite_holds_authored_endpoint) {
    mdxSequence_t sequence = { .name = "Normal", .interval = {600, 717}, .flags = 1 };
    mdxModel_t mdx = { .sequences = &sequence, .num_sequences = 1 };
    model_t model = { .mdx = &mdx };
    drawSprite_t sprite = { .model = &model, .anim = "Normal", .start_time = 100 };
    tr.viewDef.time = 200;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn_frame, 700);
    tr.viewDef.time = 217;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn_frame, 716);
    tr.viewDef.time = 999;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn_frame, 716);
}

TEST(mdx_ui, held_item_skin_reaches_model_draw_and_clears) {
    mdxSequence_t sequence = { .name = "HoldItem", .interval = {4233, 4400} };
    mdxModel_t mdx = { .sequences = &sequence, .num_sequences = 1 };
    model_t model = { .mdx = &mdx };
    texture_t icon = {0};
    drawSprite_t sprite = { .model = &model, .anim = "HoldItem", .skin = &icon, .skin_slot = 21 };
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_ASSERT(drawn_skin == &icon); T_EQ(drawn_skin_slot, 21);
    sprite.skin = NULL;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_NULL(drawn_skin);
}

/* Project the frame edge of an MDX camera: the point at half the vertical field of view must land on NDC y = +-1. */
static vec3_t mdx_camera_edge(float fov, float aspect, float vertical, float horizontal) {
    mdxCamera_t camera = { .fieldOfView = fov, .nearClip = 1, .farClip = 1000, .targetPivot = { 100, 0, 0 } };
    mdxModel_t mdx = { .cameras = &camera };
    mat4_t proj, light;
    T_ASSERT(MDLX_ExtractCamera(&MAKE(mdxCameraView_t, .model = &mdx, .aspect = aspect, .output = &proj, .light = &light)));
    return Matrix4_multiply_vector3(&proj, &(vec3_t){ 100, 100 * tanf(horizontal), 100 * tanf(vertical) });
}

/* Issue #41: retail 1.29.2 frames TFT's MainMenu3D_exp (FieldOfView 1.0466) about 7% tighter than a tangent-space
 * 4:3 diagonal did, which left the waves uncovering the bottom edge; RoC's MainMenu3d (0.5403) matched both. Only
 * vertical = FieldOfView * 3/5, the 4:3 height/diagonal share of the angle, fits both captures. */
TEST(mdx_ui, model_camera_vertical_fov_is_three_fifths_of_authored_fov) {
    float const fovs[] = { 1.0465600f, 0.5403020f };
    FOR_LOOP(i, 2) {
        float half = fovs[i] * 0.3f;
        T_FEQ(fabsf(mdx_camera_edge(fovs[i], 4.0f / 3.0f, half, 0).y), 1.0f, 0.001f);
        /* Wider windows keep the vertical framing and show more to the sides. */
        T_FEQ(fabsf(mdx_camera_edge(fovs[i], 16.0f / 9.0f, half, 0).y), 1.0f, 0.001f);
        T_FEQ(fabsf(mdx_camera_edge(fovs[i], 16.0f / 9.0f, 0, atanf(tanf(half) * 16.0f / 9.0f)).x), 1.0f, 0.001f);
    }
}

/* Fix (#2895): a unit portrait took the menus' 3/5 and was drawn up to 18% too large. Retail 1.29.2 spreads the
 * authored angle over the diagonal of the portrait's own rectangle: the focal lengths of seven cameras (20 to 120
 * degrees) in three rectangles fit height / diagonal to 0.2% (tools/parity/probes/portrait-frame.j). */
TEST(mdx_ui, portrait_camera_fov_spans_the_diagonal_of_its_rectangle) {
    struct { float w, h, focal; } const retail[] = { { 115, 109, 260.22f }, { 180, 171, 407.50f }, { 162, 154, 367.12f } };
    float const fov = 34.4f * (float)M_PI / 180.0f;
    uint32_t const saved = tr.viewDef.rdflags;
    tr.viewDef.rdflags = RDF_PORTRAIT;
    FOR_LOOP(i, sizeof(retail) / sizeof(*retail)) {
        float const up = atanf(retail[i].h * 0.5f / retail[i].focal), side = atanf(retail[i].w * 0.5f / retail[i].focal);
        T_FEQ(fabsf(mdx_camera_edge(fov, retail[i].w / retail[i].h, up, 0).y), 1.0f, 0.005f);
        T_FEQ(fabsf(mdx_camera_edge(fov, retail[i].w / retail[i].h, 0, side).x), 1.0f, 0.005f);
    }
    /* A transmission's square portrait. */
    T_FEQ(fabsf(mdx_camera_edge(fov, 1.0f, fov * 0.5f / sqrtf(2.0f), 0).y), 1.0f, 0.001f);
    tr.viewDef.rdflags = saved;
}

#include "tests/test_mdx_ui_stand.inc"
#include "tests/test_mdx_ui_portrait.inc"
#include "tests/test_mdx_ui_pause_clock.inc"
#include "tests/test_mdx_ui_weather_blend.inc"
#include "tests/test_mdx_ui_weather_size.inc"
#include "tests/test_mdx_ui_weather_cells.inc"
#include "tests/test_mdx_ui_lightning.inc"
#include "tests/test_mdx_ui_weather_emitters.inc"
#include "tests/test_mdx_ui_particle_priority.inc"
#include "tests/test_mdx_ui_particle_draw_order.inc"
#include "tests/test_mdx_ui_particle_depth.inc"
#include "tests/test_mdx_ui_particle_plane_zero.inc"
#include "tests/test_mdx_ui_particle_tail_uv.inc"
#include "tests/test_mdx_ui_particle_fog.inc"
