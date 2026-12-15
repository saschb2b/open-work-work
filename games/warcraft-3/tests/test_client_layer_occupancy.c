#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);

static unsigned occ_filled, occ_empty;

static bool occ_top(renderEntity_t const *entity, vec3_t *point) {
    (void)entity;
    *point = (vec3_t){0};
    return true;
}

static void occ_draw(texture_t const *tex, rect_t const *rect, rect_t const *uv, color32_t color) {
    (void)rect;
    (void)uv;
    (void)color;
    if (tex == cl.pics[1]) ++occ_filled;
    if (tex == cl.pics[2]) ++occ_empty;
}

/* Use the normal layout pass with neither a hover target nor a held overlay key. */
TEST(client_layout, occupied_segments_draw_without_hover) {
    uint8_t bytes[512];
    sizeBuf_t msg;
    uiFrame_t empty = {0}, bar = { .number = 1, .flags.type = FT_SEGMENTED_STATUSBAR, .stat = ENT_CARGO,
        .tex = { .index = 1, .index2 = 2 }, .size = { .width = 0.11f, .height = 0.006f } };
    renderEntity_t render = { .number = 7 };
    test_client_stubs_init();
    FOR_LOOP(i, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(i);
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, LAYER_WORLD_HOVER);
    MSG_WriteDeltaUIFrame(&msg, &empty, &bar, true);
    MSG_WriteByte(&msg, 0);
    MSG_WriteLong(&msg, 0);
    MSG_WriteShort(&msg, 0);
    msg.readcount = 0;
    CL_ParseLayout(&msg);
    cl.viewDef.entities = &render;
    cl.viewDef.num_entities = 1;
    cl.viewDef.viewport = cl.viewDef.scissor = MAKE(rect_t, 0, 0, 1, 1);
    Matrix4_identity(&cl.viewDef.viewProjectionMatrix);
    re.GetEntityOverheadPosition = occ_top;
    re.DrawImage = occ_draw;
    cl.pics[1] = (texture_t *)(uintptr_t)1;
    cl.pics[2] = (texture_t *)(uintptr_t)2;
    cl.ents[7].current = (entityState_t){ .model = 1, .flags = EF_HOVER_HEALTH | EF_OVERLAY_A,
        .stats = { [ENT_HEALTH] = 255, [ENT_CARGO] = EntityCargoPack(1, 10) } };
    cl.hover_entity = 0;
    occ_filled = occ_empty = 0;
    SCR_DrawLayout();
    T_EQ(occ_filled, 1);
    T_EQ(occ_empty, 9);
    T_EQ(cl.hover_entity, 0);
    cl.ents[7].current.player = 1;
    occ_filled = occ_empty = 0;
    SCR_DrawLayout();
    T_EQ(occ_filled, 0);
    T_EQ(occ_empty, 0);
    cl.ents[7].current.player = 0;
    cl.ents[7].current.stats[ENT_CARGO] = EntityCargoPack(0, 10);
    occ_filled = occ_empty = 0;
    SCR_DrawLayout();
    T_EQ(occ_empty, 0);
    cl.hover_entity = 7;
    SCR_DrawLayout();
    T_EQ(occ_empty, 10);
    SCR_ClearLayoutLayer(LAYER_WORLD_HOVER);
    cl.viewDef.num_entities = 0;
    cl.viewDef.entities = NULL;
}
