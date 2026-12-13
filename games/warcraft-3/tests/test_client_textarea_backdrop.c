/*
 * test_client_textarea_backdrop.c — a TEXTAREA draws its ControlBackdrop art over its whole rectangle, then its text
 * inside the inset, as 1.29.2's Game Menu Help and Tips boxes do (EscMenuTextAreaTemplate, issue #929). The layout
 * carried only a TEXTAREA's font and inset, so those boxes drew nothing behind their text.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void SCR_LayoutDrawTextArea(uiFrame_t const *frame, rect_t const *screen);

static uint32_t tab_calls, tab_backdrop_at, tab_text_at;
static drawBackdrop_t tab_backdrop;

static void tab_draw_backdrop(drawBackdrop_t const *bd) { tab_backdrop = *bd, tab_backdrop_at = ++tab_calls; }
static void tab_draw_text(drawText_t const *text) { (void)text; tab_text_at = ++tab_calls; }

TEST(client_layout, textarea_draws_its_control_backdrop_under_its_text) {
    uiBackdrop_t const art = { .Background = 2, .EdgeFile = 3, .CornerSize = 0.0125f };
    uiTextArea_t area = { .font = 1, .inset = 0.01f, .background = art };
    uiFrame_t frame = { .flags = { .type = FT_TEXTAREA }, .text = "help", .buffer = { &area, sizeof(area) } };
    rect_t const screen = { 0.1f, 0.2f, 0.3f, 0.4f };

    test_client_stubs_init();
    cl.pics[2] = (texture_t *)(uintptr_t)2, cl.pics[3] = (texture_t *)(uintptr_t)3;
    re.DrawBackdrop = tab_draw_backdrop, re.DrawText = tab_draw_text;
    tab_calls = tab_backdrop_at = tab_text_at = 0;
    SCR_LayoutDrawTextArea(&frame, &screen);
    T_EQ((int)tab_backdrop_at, 1);
    T_EQ((int)tab_text_at, 2);
    T_ASSERT(tab_backdrop.bg.texture == cl.pics[2] && tab_backdrop.edge.texture == cl.pics[3]);
    T_FEQ(tab_backdrop.screen.x, 0.1f, 0.0001f); T_FEQ(tab_backdrop.screen.w, 0.3f, 0.0001f);
    T_FEQ(tab_backdrop.screen.y, 0.2f, 0.0001f); T_FEQ(tab_backdrop.screen.h, 0.4f, 0.0001f);
    cl.pics[2] = cl.pics[3] = NULL;

    /* A TEXTAREA without ControlBackdrop (LogDialog's LogArea) draws only its text. */
    area.background = (uiBackdrop_t){ 0 };
    tab_calls = tab_backdrop_at = tab_text_at = 0;
    SCR_LayoutDrawTextArea(&frame, &screen);
    T_EQ((int)tab_backdrop_at, 0);
    T_EQ((int)tab_text_at, 1);
}
