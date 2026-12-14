/*
 * test_client_layer_order.c — a script panel (LAYER_GAME_*: multiboard, leaderboard, timers) draws over the HUD's
 * frames and under its messages and dialogs, and a HUD tooltip still draws over the panel. In 1.29.2 a multiboard's
 * title drew over the lower half of the top bar's day clock (tools/parity/probes/kern-pairs.j at 1280x720, #1409);
 * ours drew every panel first, so the clock's dial hid the title's first samples.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_set_window_size(int width, int height);
void CL_ParseLayout(sizeBuf_t *msg);
void CL_CanvasInit(void);

static char clo_order[8][32];
static uint32_t clo_count;

static vec2_t clo_text_size(drawText_t const *text) { (void)text; return MAKE(vec2_t, 0.1f, 0.01f); }

static void clo_draw(drawText_t const *text) {
    if (text->text && clo_count < 8) snprintf(clo_order[clo_count++], sizeof(clo_order[0]), "%s", text->text);
}

/* Where `text` was drawn in this pass, or -1. */
static int32_t clo_at(cstring_t text) {
    FOR_LOOP(i, clo_count) if (strstr(clo_order[i], text)) return (int32_t)i;
    return -1;
}

/* One layer: a text frame at the root's top-left, with an optional tooltip, and the layer's tooltip frame. */
static void clo_layer(uint32_t layer, cstring_t text, cstring_t tooltip) {
    uint8_t buf[1024];
    sizeBuf_t sb = { .data = buf, .maxsize = sizeof(buf) };
    uiFrame_t empty = {0};
    uiFrame_t label = { .number = 1, .flags = { .type = FT_TEXT }, .color = COLOR32_WHITE, .text = text,
                        .tooltip = tooltip };
    uiFrame_t tip = { .number = 2, .flags = { .type = FT_TOOLTIPTEXT }, .color = COLOR32_WHITE };
    uiLabel_t style = {0};
    uiTooltip_t tipstyle = {0};

    label.size.width = 0.20f, label.size.height = 0.02f;
    tip.size.width = 0.20f, tip.size.height = 0.10f;
    MSG_WriteByte(&sb, layer);
    MSG_WriteDeltaUIFrame(&sb, &empty, &label, true);
    MSG_WriteByte(&sb, sizeof(style)); MSG_Write(&sb, &style, sizeof(style));
    if (tooltip) {
        MSG_WriteDeltaUIFrame(&sb, &empty, &tip, true);
        MSG_WriteByte(&sb, sizeof(tipstyle)); MSG_Write(&sb, &tipstyle, sizeof(tipstyle));
    }
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
}

static void clo_setup(void) {
    test_client_stubs_init(); CL_WindowClear();
    test_client_stubs_set_window_size(1024, 768);
    CL_CanvasInit();
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    re.GetTextSize = clo_text_size; re.DrawText = clo_draw;
    clo_count = 0;
}

static void clo_teardown(void) { FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer); }

TEST(client_layout, script_panels_draw_over_the_hud_and_under_messages) {
    clo_setup();
    clo_layer(LAYER_CONSOLE, "console", NULL);
    clo_layer(LAYER_GAME_3, "board", NULL);
    clo_layer(LAYER_MESSAGE, "message", NULL);
    SCR_DrawLayout();
    T_ASSERT(clo_at("console") >= 0);
    T_ASSERT(clo_at("console") < clo_at("board")); /* the board over the top bar's clock (#1409) */
    T_ASSERT(clo_at("board") < clo_at("message"));
    clo_teardown();
}

TEST(client_layout, a_hud_tooltip_draws_over_a_script_panel) {
    clo_setup();
    clo_layer(LAYER_CONSOLE, "gold", "Gold help");
    clo_layer(LAYER_GAME_3, "board", NULL);
    SCR_LayoutMouseEvent(&MAKE(layoutMouseEvent_t, .event = MENU_MOUSE_MOVE, .x = 4, .y = 4)); /* hover "gold" */
    SCR_DrawLayout();
    T_ASSERT(clo_at("Gold help") >= 0);
    T_ASSERT(clo_at("board") < clo_at("Gold help"));
    clo_teardown();
}
