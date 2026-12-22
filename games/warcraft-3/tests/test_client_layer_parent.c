/*
 * test_client_layer_parent.c - a frame's parent is a frame of its layout. The number comes from the host as a short,
 * over a table of MAX_LAYOUT_OBJECTS: one past the table was laid out as a frame all the same, and the rectangle worked
 * out for it went wherever the bytes found there said.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

TEST(client_layout, a_parent_past_the_frame_table_is_the_root) {
    uint8_t data[128];
    uiFrame_t const none = { 0 };
    uiFrame_t const frame = { .number = 1, .parent = MAX_LAYOUT_OBJECTS, .flags = { .type = FT_TEXTURE } };
    FOR_LOOP(window, 2) {
        sizeBuf_t msg = { .data = data + sizeof(uint32_t), .maxsize = sizeof(data) - sizeof(uint32_t) };
        if (window) MSG_WriteDeltaUIWindowFrame(&msg, &none, &frame, true);
        else MSG_WriteDeltaUIFrame(&msg, &none, &frame, true);
        MSG_WriteByte(&msg, 0);
        MSG_WriteLong(&msg, 0); MSG_WriteShort(&msg, 0);
        if (window) MSG_WriteLong(&msg, 1), MSG_WriteByte(&msg, 0); /* a window's texts: the empty one */
        memcpy(data, &msg.cursize, sizeof(uint32_t)); /* the parsers keep a layout behind its size */
        if (window) SCR_ClearWindow(data);
        else SCR_ClearLayer(data, LAYER_CONSOLE);
        T_EQ(SCR_NumFrames(), 2u);
        T_EQ(SCR_Frame(1)->parent, 0u);
    }
    SCR_Clear(NULL);
}
