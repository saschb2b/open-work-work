/*
 * test_client_blank_button_label.c — a SIMPLEBUTTON whose label is empty arrives with no text, and the client draws
 * its art and no label. Battleships Crossfire 4.70 blanks the upper bar's Menu button (war3mapSkin.txt
 * `KEY_MENU= `); SCR_LayoutSimpleButton handed the renderer the NULL label and the game crashed on its first frame.
 */
#include "test.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void SCR_LayoutSimpleButton(uiFrame_t const *frame, rect_t const *screen);

static uint32_t blank_label_draws;

static void capture_label(drawText_t const *arg) { (void)arg; blank_label_draws++; }

TEST(client_layout, simple_button_without_a_label_draws_no_text) {
    uiSimpleButton_t button = { 0 };
    uiFrame_t frame = { .flags = { .type = FT_SIMPLEBUTTON }, .buffer = { .data = &button, .size = sizeof(button) } };
    rect_t const screen = { 0.22f, 0.0f, 0.085f, 0.022f };
    test_client_stubs_init();
    re.DrawText = capture_label;
    blank_label_draws = 0;
    SCR_LayoutSimpleButton(&frame, &screen);
    T_EQ(blank_label_draws, 0);
    frame.text = "Menu (F10)";
    SCR_LayoutSimpleButton(&frame, &screen);
    T_EQ(blank_label_draws, 1);
}
