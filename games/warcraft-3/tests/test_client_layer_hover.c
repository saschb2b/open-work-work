/* Persistent layout replacements can reuse frame numbers at different positions (#2084). */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);

typedef struct {
    uint32_t number;
    float x;
    cstring_t tooltip;
} hoverSlot_t;

static char hover_drawn[96];

static void hover_draw(drawText_t const *text) {
    if (text->text) snprintf(hover_drawn, sizeof(hover_drawn), "%s", text->text);
}

/* Apply a complete server message, including the empty replacement used to clear a persistent layer. */
static void hover_card(hoverSlot_t const *slots, uint32_t count) {
    uint8_t bytes[1024];
    sizeBuf_t msg;
    uiFrame_t const empty = { 0 };
    uiTooltip_t const style = { 0 };
    uiFrame_t const tip = { .number = 1, .flags = { .type = FT_TOOLTIPTEXT }, .size = { 0.25f, 0.1f },
                            .color = COLOR32_WHITE };

    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, svc_layout);
    MSG_WriteByte(&msg, LAYER_COMMANDBAR);
    FOR_LOOP(i, count) {
        uiFrame_t frame = { .number = slots[i].number, .flags = { .type = FT_FRAME }, .size = { 0.1f, 0.1f },
                            .onclick = "+layout_test", .tooltip = slots[i].tooltip };
        frame.points.x[FPP_MIN] = (uiFramePoint_t){ .used = 1, .offset = slots[i].x * UI_FRAMEPOINT_SCALE };
        MSG_WriteDeltaUIFrame(&msg, &empty, &frame, true);
        MSG_WriteByte(&msg, 0);
    }
    if (count) {
        MSG_WriteDeltaUIFrame(&msg, &empty, &tip, true);
        MSG_WriteByte(&msg, sizeof(style));
        MSG_Write(&msg, &style, sizeof(style));
    }
    MSG_WriteLong(&msg, 0);
    MSG_WriteShort(&msg, 0);
    CL_ParseServerMessage(&msg);
}

static void hover_move_to_first_cell(void) {
    mouse.origin = (vec2_t){ 16, 16 };
    SCR_LayoutMouseEvent(&MAKE(layoutMouseEvent_t, .event = MENU_MOUSE_MOVE, .x = 16, .y = 16));
}

static void hover_expect(cstring_t text) {
    hover_drawn[0] = '\0';
    SCR_DrawLayout();
    T_STREQ(hover_drawn, text);
    T_EQ(cls.netchan.message.cursize, 0);
}

TEST(client_layout, stationary_hover_resolves_replaced_and_empty_cells) {
    static hoverSlot_t const priest[] = { { 2, 0.0f, "Heal" } };
    static hoverSlot_t const sorceress[] = { { 2, 0.2f, "Invisibility" }, { 3, 0.0f, "Slow" } };
    static hoverSlot_t const empty_cell[] = { { 2, 0.2f, "Heal" } };
    static hoverSlot_t const hall[] = { { 2, 0.2f, "Upgrade to Keep" }, { 4, 0.0f, "Train Peasant" } };
    uint8_t outgoing[128];

    test_client_stubs_init();
    CL_WindowClear();
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    cls.state = ca_active;
    SZ_Init(&cls.netchan.message, outgoing, sizeof(outgoing));
    re.DrawText = hover_draw;

    hover_card(priest, 1);
    hover_move_to_first_cell();
    hover_expect("Heal");
    hover_card(sorceress, 2);
    hover_expect("Slow");
    hover_card(empty_cell, 1);
    hover_expect("");
    hover_card(hall, 2);
    hover_expect("Train Peasant");
    hover_card(NULL, 0);
    hover_expect("");
    hover_card(hall, 2);
    hover_expect("Train Peasant");
    hover_card(NULL, 0);
    test_client_stubs_init();
}
