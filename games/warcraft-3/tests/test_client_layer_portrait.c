/* Client portrait model resolution and tint forwarding (issue #2800). */
#include "test.h"
#include "../../client/client.h"

void test_client_stubs_init(void);
void test_client_stubs_set_existing_file(cstring_t path);
void SCR_LayoutDrawPortrait(uiFrame_t const *frame, rect_t const *screen);

static char clp_loaded[4][MAX_PATHLEN];
static uint32_t clp_load_count;
static uint32_t clp_release_count;
static bool clp_info_valid = true;
static renderEntity_t clp_drawn_entity;
static uint32_t clp_render_count;

static model_t *clp_load_model(cstring_t name) {
    uint32_t slot = clp_load_count++;
    if (slot < 4) strlcpy(clp_loaded[slot], name ? name : "", sizeof(clp_loaded[slot]));
    return (model_t *)(uintptr_t)(slot + 1);
}

static void clp_release_model(model_t *model) {
    (void)model;
    clp_release_count++;
}

static bool clp_get_model_info(model_t *model, modelInfo_t *info) {
    (void)model;
    if (!clp_info_valid) return false;
    if (info) memset(info, 0, sizeof(*info));
    return true;
}

static bool clp_set_anim(model_t const *model, cstring_t anim, renderEntity_t *entity) {
    (void)model; (void)anim; (void)entity;
    return true;
}

static uint32_t clp_drawn_rdflags;
static void clp_render_frame(viewDef_t const *view) {
    clp_render_count++;
    if (view && view->num_entities > 0) clp_drawn_entity = view->entities[0];
    if (view) clp_drawn_rdflags = view->rdflags;
}

TEST(client_portrait, resolves_uppercase_and_dot_directory_and_map_scope_portraits) {
    test_client_stubs_init();
    __typeof__(re.LoadModel) old_load = re.LoadModel;
    __typeof__(re.ReleaseModel) old_release = re.ReleaseModel;
    __typeof__(re.GetModelInfo) old_info = re.GetModelInfo;
    re.LoadModel = clp_load_model;
    re.ReleaseModel = clp_release_model;
    re.GetModelInfo = clp_get_model_info;
    clp_info_valid = true;

    /* 1. Uppercase .MDX and a directory containing ".m" must resolve basename_Portrait.mdx. */
    clp_load_count = clp_release_count = 0;
    strlcpy(cl.configstrings[CS_MODELS + 1], "war3mapImported\\v1.models\\Hero.MDX", sizeof(cl.configstrings[0]));
    test_client_stubs_set_existing_file("war3mapImported\\v1.models\\Hero_Portrait.mdx");
    CL_RegisterConfigString(CS_MODELS + 1);
    T_EQ(clp_load_count, 2);
    T_STREQ(clp_loaded[0], "war3mapImported\\v1.models\\Hero.MDX");
    T_STREQ(clp_loaded[1], "war3mapImported\\v1.models\\Hero_Portrait.mdx");
    T_NOT_NULL(cl.portraits[1]);

    /* 2. Map-scoped imported _Portrait.mdx must be found via CS_ASSET_SCOPE before priority_archive mounts. */
    clp_load_count = clp_release_count = 0;
    strlcpy(cl.configstrings[CS_ASSET_SCOPE], "Maps\\Download\\Custom.w3x", sizeof(cl.configstrings[0]));
    strlcpy(cl.configstrings[CS_MODELS + 2], "war3mapImported\\Tower.mdx", sizeof(cl.configstrings[0]));
    test_client_stubs_set_existing_file("Maps\\Download\\Custom.w3x\\war3mapImported\\Tower_Portrait.mdx");
    CL_RegisterConfigString(CS_MODELS + 2);
    T_EQ(clp_load_count, 2);
    T_STREQ(clp_loaded[1], "war3mapImported\\Tower_Portrait.mdx");
    T_NOT_NULL(cl.portraits[2]);

    /* 3. An empty/corrupt _Portrait.mdx placeholder (GetModelInfo false) must not mask cl.models[i]. */
    clp_load_count = clp_release_count = 0;
    clp_info_valid = false;
    strlcpy(cl.configstrings[CS_MODELS + 3], "war3mapImported\\BadPort.mdx", sizeof(cl.configstrings[0]));
    test_client_stubs_set_existing_file("war3mapImported\\BadPort_Portrait.mdx");
    CL_RegisterConfigString(CS_MODELS + 3);
    T_EQ(clp_load_count, 2);
    T_EQ(clp_release_count, 1);
    T_NULL(cl.portraits[3]);

    re.LoadModel = old_load;
    re.ReleaseModel = old_release;
    re.GetModelInfo = old_info;
    test_client_stubs_set_existing_file("");
}

TEST(client_portrait, draw_portrait_forwards_frame_color_as_entity_tint) {
    test_client_stubs_init();
    __typeof__(re.SetEntityAnimFrame) old_anim = re.SetEntityAnimFrame;
    __typeof__(re.RenderFrame) old_render = re.RenderFrame;
    re.SetEntityAnimFrame = clp_set_anim;
    re.RenderFrame = clp_render_frame;
    cl.models[4] = (model_t *)(uintptr_t)44;

    rect_t const screen = { 0.2f, 0.45f, 0.08f, 0.12f };
    uiFrame_t frame = {
        .number = 9, .flags.type = FT_PORTRAIT, .tex.index = 4, .stat = 1,
        .color = MAKE(color32_t, 255, 40, 20, 128), .text = "Portrait",
    };
    clp_render_count = 0;
    memset(&clp_drawn_entity, 0, sizeof(clp_drawn_entity));
    SCR_LayoutDrawPortrait(&frame, &screen);
    T_EQ(clp_render_count, 1);
    T_ASSERT(clp_drawn_rdflags & RDF_PORTRAIT); /* lit as a portrait, not as a menu scene (#2890) */
    T_ASSERT(clp_drawn_entity.tint_valid);
    T_EQ(clp_drawn_entity.tint.r, 255);
    T_EQ(clp_drawn_entity.tint.g, 40);
    T_EQ(clp_drawn_entity.tint.b, 20);
    T_EQ(clp_drawn_entity.tint.a, 128);

    /* Zeroed frame color keeps the renderer's default white tint. */
    frame.color = (color32_t){ 0 };
    memset(&clp_drawn_entity, 0, sizeof(clp_drawn_entity));
    SCR_LayoutDrawPortrait(&frame, &screen);
    T_ASSERT(!clp_drawn_entity.tint_valid);

    re.SetEntityAnimFrame = old_anim;
    re.RenderFrame = old_render;
}

static struct { uint32_t which, count; rect_t rect; } clp_sample;
static void clp_draw_sample(uint32_t which, rect_t const *rect) { clp_sample.which = which, clp_sample.rect = *rect, clp_sample.count++; }

/* A page's picture has no model of the server's: the viewer's renderer draws the one of that number. */
TEST(client_layer_portrait, a_sample_is_the_viewers_own) {
    refExport_t const saved = re;
    rect_t const screen = { .1f, .2f, .06f, .04f };
    uiFrame_t const frame = { .flags.type = FT_MODEL, .text = UI_SAMPLE_PREFIX "11" };
    clp_sample.count = 0;
    re = (refExport_t){ .DrawSample = clp_draw_sample };
    SCR_LayoutDrawPortrait(&frame, &screen);
    re = (refExport_t){ 0 };
    SCR_LayoutDrawPortrait(&frame, &screen); /* a renderer without samples draws none */
    re = saved;
    T_EQ(clp_sample.count, 1u);
    T_EQ(clp_sample.which, 11u);
    T_FEQ(clp_sample.rect.w, screen.w, 0.0001f);
}
