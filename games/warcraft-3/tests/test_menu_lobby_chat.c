/* test_menu_lobby_chat.c — the LAN lobby's chat is GameChatroom.fdf's TEXTAREA "ChatTextArea" (issue #524), as in
 * retail 1.29.2: whole lines on TextAreaLineHeight + TextAreaLineGap, the newest at the bottom of the box once it is
 * full, older ones scrolled up and back in with ChatScrollBar and the wheel, at most TextAreaMaxLines kept. The
 * renderer here measures a text as its line count times the line advance it is given, so a line's place is exact. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static refExport_t mlch_renderer, *mlch_base;
static drawText_t mlch_drawn; /* the last DrawText of a text holding "Line " */
static uint32_t mlch_draws;

static uint32_t mlch_lines(cstring_t text) {
    uint32_t n = 1;
    for (cstring_t p = text; p && *p; p++) n += *p == '\n';
    return n;
}

static vec2_t mlch_text_size(drawText_t const *dt) {
    if (dt->lineAdvance > 0.0f && dt->text && *dt->text) return MAKE(vec2_t, dt->textWidth, mlch_lines(dt->text) * dt->lineAdvance);
    return mlch_base->GetTextSize(dt);
}

static void mlch_draw_text(drawText_t const *dt) {
    if (dt->text && strstr(dt->text, "Line ")) mlch_drawn = *dt, mlch_draws++;
    mlch_base->DrawText(dt);
}

static refExport_t *mlch_get_renderer(void) { return &mlch_renderer; }

/* The y where the drawn text puts its line `index` (0 = the oldest kept). */
static float mlch_line_y(uint32_t index) { return mlch_drawn.rect.y + index * mlch_drawn.lineAdvance; }

static bool mlch_line_shown(uint32_t index) {
    float const y = mlch_line_y(index);
    return y >= mlch_drawn.clip.y - 0.0001f && y + mlch_drawn.lineAdvance <= mlch_drawn.clip.y + mlch_drawn.clip.h + 0.0001f;
}

static void mlch_draw(void) {
    mlch_draws = 0;
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
}

/* Wheel ticks over a frame, through the menu's own mouse dispatch. */
static void mlch_wheel(frameDef_t const *frame, int ticks) {
    rect_t box, scene = mlch_renderer.GetUISceneRect();
    size2_t const win = mlch_renderer.GetWindowSize();

    T_ASSERT(UI_FrameLaidOutRect(frame, &box));
    M_MouseEvent(MENU_MOUSE_SCROLL, (int)((box.x + box.w * 0.5f - scene.x) / scene.w * win.width),
                 (int)((box.y + box.h * 0.5f - scene.y) / scene.h * win.height), MENU_MOUSE_PARAM(0, ticks), 0);
}

TEST(menu_lobby_chat, the_newest_line_stays_in_the_box_and_older_ones_scroll) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 1, .local_slot = 0,
        .slots = { { .visible = true, .occupied = true, .client = 0, .type = LOBBY_SLOT_HUMAN, .handicap = 100,
                     .name = "Host" } } };
    menuExport_t api;
    frameDef_t *area, *bar;
    char line[32];

    test_glue_setup();
    mlch_base = mi.GetRenderer();
    mlch_renderer = *mlch_base;
    mlch_renderer.GetTextSize = mlch_text_size;
    mlch_renderer.DrawText = mlch_draw_text;
    mi.GetRenderer = mlch_get_renderer;
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    area = UI_FindFrame("ChatTextArea");
    bar = UI_FindFrame("ChatScrollBar");
    T_NOT_NULL(area); T_NOT_NULL(bar);
    if (!area || !bar) goto done;

    /* Three lines fill the box from its top; nothing to scroll yet. */
    for (uint32_t i = 1; i <= 3; i++) snprintf(line, sizeof(line), "Line %02u", (unsigned)i), api.LobbyChat(line, false);
    mlch_draw();
    T_ASSERT(mlch_draws > 0);
    T_FEQ(mlch_drawn.lineAdvance, 0.0115f, 0.0001f); /* TextAreaLineHeight 0.01 + TextAreaLineGap 0.0015 */
    T_ASSERT(mlch_drawn.flags & DRAW_CLIP);
    T_FEQ(mlch_line_y(0), mlch_drawn.clip.y, 0.0001f);
    T_ASSERT(bar->Slider.MaxValue <= bar->Slider.MinValue);

    /* Twenty: the box (0.094375 high) shows 8, the newest at the bottom, the first 12 scrolled up. */
    for (uint32_t i = 4; i <= 20; i++) snprintf(line, sizeof(line), "Line %02u", (unsigned)i), api.LobbyChat(line, false);
    mlch_draw();
    T_ASSERT(mlch_line_shown(19));
    T_ASSERT(mlch_line_shown(12));
    T_ASSERT(!mlch_line_shown(11));
    T_FEQ(bar->Slider.MaxValue, 12.0f, 0.001f);
    T_FEQ(bar->Slider.InitialValue, 0.0f, 0.001f); /* a vertical slider's minimum is its bottom */

    /* The wheel up over the text shows older lines; a new line then keeps the view where it is. */
    mlch_wheel(area, 3);
    mlch_draw();
    T_ASSERT(mlch_line_shown(9));
    T_ASSERT(!mlch_line_shown(17));
    api.LobbyChat("Line 21", false);
    mlch_draw();
    T_ASSERT(mlch_line_shown(9));
    T_ASSERT(!mlch_line_shown(20));

    /* Back down, and the next line follows to the bottom again. */
    mlch_wheel(area, -10);
    api.LobbyChat("Line 22", false);
    mlch_draw();
    T_ASSERT(mlch_line_shown(21));
    T_ASSERT(!mlch_line_shown(13));

    /* TextAreaMaxLines 128: the oldest go first. */
    for (uint32_t i = 23; i <= 140; i++) snprintf(line, sizeof(line), "Line %03u", (unsigned)i), api.LobbyChat(line, false);
    T_EQ(mlch_lines(area->Text), 128);
    T_NULL(strstr(area->Text, "Line 12\n"));
    T_NOT_NULL(strstr(area->Text, "Line 140"));
    mlch_draw();
    T_ASSERT(mlch_line_shown(127));

done:
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
