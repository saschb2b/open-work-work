/* #534. The renderer treats <Icon,1> as text only when the client supplies no icon table. */
#include "test.h"
#include "../../client/client.h"

void test_client_stubs_init(void);
void SCR_LayoutDrawListBox(uiFrame_t const *frame, rect_t const *screen);

static bool row_drawn;
static texture_t const **row_icons;

static void capture_row(drawText_t const *text) {
    row_drawn = true;
    T_STREQ(text->text, "<Icon,1>");
    row_icons = text->icons;
}

TEST(client_layout, literal_icon_in_label) {
    uiLabel_t label = { .flags = UILABEL_CUT_AT_WRAP | UILABEL_MAX_LINES(2) };
    uiFrame_t frame = { .parent = UI_PARENT, .flags.type = FT_STRING };
    drawText_t text;
    test_client_stubs_init();
    text = SCR_GetDrawText(&frame, 0.1f, "<Icon,1>", &label);
    T_STREQ(text.text, "<Icon,1>");
    T_NULL(text.icons);
    label.flags |= UILABEL_ICONS;
    text = SCR_GetDrawText(&frame, 0.1f, "<Icon,1> 100", &label);
    T_ASSERT(text.icons == cl.pics);
    T_EQ(text.maxLines, 2);
}

TEST(client_layout, literal_icon_in_list_row) {
    uiListBox_t list = { .itemHeight = 0.020f, .selectedIndex = -1 };
    uiFrame_t frame = { .number = 1, .flags.type = FT_LISTBOX, .text = "<Icon,1>\tkey",
                        .size = { .width = 0.2f, .height = 0.1f } };
    rect_t screen = { 0, 0, 0.2f, 0.1f };
    test_client_stubs_init();
    SCR_Clear(NULL);
    frame.buffer.data = &list;
    frame.buffer.size = sizeof(list);
    row_drawn = false;
    re.DrawText = capture_row;
    SCR_LayoutDrawListBox(&frame, &screen);
    T_ASSERT(row_drawn);
    T_NULL(row_icons);
    list.text.flags = UILABEL_ICONS;
    SCR_LayoutDrawListBox(&frame, &screen);
    T_ASSERT(row_icons == cl.pics);
}
