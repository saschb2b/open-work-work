/* The rows of the hover layer take their width from the size of the thing under the cursor (#3086): 1.29.2 gives a
 * Footman's bars 46 pixels at 1024x768 and a Barracks' 230. The server's layout is the same for every entity, so a row
 * names the width per unit of selection radius in `value`. */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void CL_ParseLayout(sizeBuf_t *msg);
void SCR_LayoutDrawSegmentedStatusbar(uiFrame_t const *frame, rect_t const *screen);

#define BARS_ENTITY 7 // snapshot slot of the thing under the cursor
#define BARS_MARGIN 0.001f // FDF units the frame reaches past the bar

static void bars_anchor(uiFramePoint_t *point, uint8_t target, uint16_t to, float offset) {
    point->used = 1; point->targetPos = target; point->relativeTo = to;
    point->offset = (int16_t)(offset * UI_FRAMEPOINT_SCALE);
}

/* A row, its frame one margin wider on every side, and its bar, which fills the row. */
static void bars_layout(uint32_t layer, uint32_t stat) {
    uint8_t bytes[512];
    sizeBuf_t msg;
    uiFrame_t const empty = { 0 };
    uiFrame_t row = { .number = 1, .flags.type = FT_FRAME, .stat = stat, .value = 0.001f, .size.height = 0.004f };
    uiFrame_t frame = { .number = 2, .parent = 1, .flags.type = FT_TEXTURE, .stat = stat, .tex.index = 1 };
    uiFrame_t bar = { .number = 3, .parent = 1, .flags.type = FT_SIMPLESTATUSBAR, .stat = stat, .tex.index = 1 };

    bars_anchor(&row.points.x[FPP_MID], FPP_MID, 0, 0);
    bars_anchor(&row.points.y[FPP_MAX], FPP_MIN, 0, 0);
    bars_anchor(&frame.points.x[FPP_MIN], FPP_MIN, 1, -BARS_MARGIN);
    bars_anchor(&frame.points.x[FPP_MAX], FPP_MAX, 1, BARS_MARGIN);
    bars_anchor(&frame.points.y[FPP_MIN], FPP_MIN, 1, BARS_MARGIN);
    bars_anchor(&frame.points.y[FPP_MAX], FPP_MAX, 1, -BARS_MARGIN);
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, layer);
    MSG_WriteDeltaUIFrame(&msg, &empty, &row, true); MSG_WriteByte(&msg, 0);
    MSG_WriteDeltaUIFrame(&msg, &empty, &frame, true); MSG_WriteByte(&msg, 0);
    MSG_WriteDeltaUIFrame(&msg, &empty, &bar, true); MSG_WriteByte(&msg, 0);
    MSG_WriteLong(&msg, 0);
    MSG_WriteShort(&msg, 0);
    msg.readcount = 0;
    CL_ParseLayout(&msg);
}

static void bars_under_cursor(float radius) {
    cl.hover_entity = BARS_ENTITY;
    cl.ents[BARS_ENTITY].current = (entityState_t){ .model = 1, .flags = EF_HOVER_HEALTH, .radius = radius,
        .stats = { [ENT_HEALTH] = 255 } };
    SCR_ClearLayer(cl.layout[LAYER_WORLD_HOVER], LAYER_WORLD_HOVER);
    rect_t const root = { 0.4f, 0.3f, 0, 0 };
    SCR_SetLayoutRoot(&root);
}

TEST(client_layout, hover_rows_are_as_wide_as_the_selection_radius) {
    static float const radii[] = { 36, 72, 180 };
    test_client_stubs_init();
    bars_layout(LAYER_WORLD_HOVER, UI_STAT_CONTEXT_HEALTH);
    FOR_LOOP(i, sizeof(radii) / sizeof(radii[0])) {
        bars_under_cursor(radii[i]);
        rect_t const row = *SCR_LayoutRect(SCR_Frame(1)), frame = *SCR_LayoutRect(SCR_Frame(2));
        rect_t const bar = *SCR_LayoutRect(SCR_Frame(3));
        T_FEQ(row.w, radii[i] * 0.001f, 0.0001f);
        T_FEQ(row.x + row.w / 2, 0.4f, 0.0001f);
        T_FEQ(row.y, 0.3f - 0.004f, 0.0001f); T_FEQ(row.h, 0.004f, 0.0001f);
        T_FEQ(bar.x, row.x, 0.0001f); T_FEQ(bar.w, row.w, 0.0001f);
        T_FEQ(bar.y, row.y, 0.0001f); T_FEQ(bar.h, row.h, 0.0001f);
        T_FEQ(frame.x, row.x - BARS_MARGIN, 0.0001f); T_FEQ(frame.w, row.w + 2 * BARS_MARGIN, 0.0001f);
        T_FEQ(frame.y, row.y - BARS_MARGIN, 0.0001f); T_FEQ(frame.h, row.h + 2 * BARS_MARGIN, 0.0001f);
    }
    SCR_ClearLayoutLayer(LAYER_WORLD_HOVER);
}

/* `value` means something else in every other layer: a content box keeps its padding there. */
TEST(client_layout, only_the_hover_layer_sizes_rows_by_radius) {
    test_client_stubs_init();
    bars_layout(LAYER_INFOPANEL, 0);
    bars_under_cursor(72);
    SCR_ClearLayer(cl.layout[LAYER_INFOPANEL], LAYER_INFOPANEL);
    T_FEQ(SCR_LayoutRect(SCR_Frame(1))->w, 0, 0.0001f);
    SCR_ClearLayoutLayer(LAYER_INFOPANEL);
}

static color32_t bars_colors[4];
static uint32_t bars_draws;

static void bars_draw(texture_t const *tex, rect_t const *rect, rect_t const *uv, color32_t color) {
    (void)tex; (void)rect; (void)uv;
    if (bars_draws < 4) bars_colors[bars_draws] = color;
    bars_draws++;
}

/* 1.29.2 draws the empty places of a transport as a faint trace of the bar, so they need a colour of their own. */
TEST(client_layout, empty_segments_take_their_own_colour) {
    uiFrame_t frame = { .stat = ENT_CARGO, .tex = { .index = 1, .index2 = 1, .coord = { 10, 20, 30, 40 } },
        .color = { 1, 2, 3, 4 } };
    rect_t const screen = { 0.1f, 0.2f, 0.04f, 0.004f };
    void (*draw)(texture_t const *, rect_t const *, rect_t const *, color32_t) = re.DrawImage;
    test_client_stubs_init();
    bars_under_cursor(36);
    cl.ents[BARS_ENTITY].current.stats[ENT_CARGO] = EntityCargoPack(1, 2);
    cl.pics[1] = (texture_t *)(uintptr_t)1;
    bars_draws = 0; re.DrawImage = bars_draw;
    SCR_LayoutDrawSegmentedStatusbar(&frame, &screen);
    re.DrawImage = draw;
    T_EQ(bars_draws, 2);
    T_EQ(bars_colors[0].r, 1); T_EQ(bars_colors[0].a, 4);
    T_EQ(bars_colors[1].r, 10); T_EQ(bars_colors[1].g, 20); T_EQ(bars_colors[1].b, 30); T_EQ(bars_colors[1].a, 40);
    cl.pics[1] = NULL;
}
