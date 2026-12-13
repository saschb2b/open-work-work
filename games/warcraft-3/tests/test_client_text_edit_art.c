/* #952. An edit's selection tint must never colour its backdrop. */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void SCR_LayoutDrawEditBox(uiFrame_t const *frame, rect_t const *screen);

static drawBackdrop_t box;

static void capture_box(drawBackdrop_t const *bd) { box = *bd; }

TEST(client_layout, edit_art_ignores_selection_colour) {
    uiEditBox_t edit = { .background = { .Background = 2, .EdgeFile = 3 } };
    uiFrame_t frame = { .flags = { .type = FT_EDITBOX }, .buffer = { &edit, sizeof(edit) } };
    rect_t const screen = { 0.1f, 0.2f, 0.3f, 0.04f };

    test_client_stubs_init();
    cl.pics[2] = (texture_t *)(uintptr_t)2, cl.pics[3] = (texture_t *)(uintptr_t)3;
    re.DrawBackdrop = capture_box;
    FOR_LOOP(i, 2) {
        box = (drawBackdrop_t){ 0 };
        SCR_LayoutDrawEditBox(&frame, &screen);
        T_ASSERT(box.bg.texture == cl.pics[2] && box.edge.texture == cl.pics[3]);
        T_EQ(box.bg.color.a, 255);
        T_EQ(box.edge.color.a, 255);
        T_EQ(box.bg.color.r, 255);
        frame.color = MAKE(color32_t, 30, 60, 90, 180);
    }
    test_client_stubs_init();
}
