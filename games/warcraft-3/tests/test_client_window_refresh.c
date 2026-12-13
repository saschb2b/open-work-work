/*
 * test_client_window_refresh.c - a window sent with UI_WINDOW_REFRESH replaces the open window of its unique class and
 * is dropped when no such window is open. A multiplayer pause rewrites each player's open game menu, its Pause Game
 * turning into Resume Game, without opening the menu of a player who had closed it (issue #554).
 */
#include "test.h"
#include "../../client/client.h"

void test_client_stubs_init(void);

static char refresh_drawn[64];

static vec2_t refresh_text_size(drawText_t const *text) { (void)text; return MAKE(vec2_t, 0.018f, 0.012f); }
static void refresh_capture(drawText_t const *text) { snprintf(refresh_drawn, sizeof(refresh_drawn), "%s", text->text); }

/* One svc_window holding one text frame, as the game writes a dialog; id 5 of unique class 55. */
static void refresh_send(uint32_t flags, cstring_t text) {
    uint8_t buf[512], arena[64] = { 0 };
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_TEXT }, .text = (cstring_t)(uintptr_t)1 };
    uiLabel_t label = { 0 };
    uint32_t const size = (uint32_t)strlen(text) + 2;
    SZ_Init(&sb, buf, sizeof(buf));
    snprintf((char *)arena + 1, sizeof(arena) - 1, "%s", text);
    frame.size.width = 0.2f; frame.size.height = 0.1f;
    MSG_WriteByte(&sb, svc_window); MSG_WriteByte(&sb, UI_WINDOW_OPEN);
    MSG_WriteLong(&sb, 5); MSG_WriteLong(&sb, 55); MSG_WriteLong(&sb, UI_WINDOW_MODAL | UI_WINDOW_UNIQUE | flags);
    MSG_WriteDeltaUIWindowFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, sizeof(label)); MSG_Write(&sb, &label, sizeof(label));
    MSG_WriteLong(&sb, 0); MSG_WriteShort(&sb, 0);
    MSG_WriteLong(&sb, size); MSG_Write(&sb, arena, size);
    sb.readcount = 0;
    CL_ParseServerMessage(&sb);
}

/* What the open windows draw, "" when none is open. */
static cstring_t refresh_draw(void) {
    refresh_drawn[0] = '\0';
    CL_WindowDraw();
    return refresh_drawn;
}

TEST(client_window, refresh_replaces_an_open_window_and_never_opens_one) {
    test_client_stubs_init(); CL_WindowClear();
    re.GetTextSize = refresh_text_size; re.DrawText = refresh_capture;
    refresh_send(UI_WINDOW_REFRESH, "Resume Game");
    T_ASSERT(!CL_WindowModalActive());
    T_STREQ(refresh_draw(), "");
    refresh_send(0, "Pause Game");
    T_ASSERT(CL_WindowModalActive());
    T_STREQ(refresh_draw(), "Pause Game");
    refresh_send(UI_WINDOW_REFRESH, "Resume Game");
    T_ASSERT(CL_WindowModalActive());
    T_STREQ(refresh_draw(), "Resume Game");
    CL_WindowClose(5);
    refresh_send(UI_WINDOW_REFRESH, "Pause Game");
    T_ASSERT(!CL_WindowModalActive());
    T_STREQ(refresh_draw(), "");
    CL_WindowClear();
}
