/*
 * test_client_layer_circle.c - a layout says which frame holds each frame and which ones it hangs on, by numbers from
 * the host. Nothing kept them from leading back to where they started: the client followed such a circle until its
 * stack ran out, or for ever. Frames that hang on one another by several points each are no circle, but the ways
 * through them multiply: forty frames in a row took longer than anyone waits.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

#define CLC_CHAIN 40u // frames hung on one another by three points each; 3^39 ways to the first

static uiFramePoint_t clc_on(uint32_t frame, uiFramePointPos_t at, float down) {
    return (uiFramePoint_t){ .used = 1, .targetPos = at, .relativeTo = frame, .offset = -down * UI_FRAMEPOINT_SCALE };
}

/* `list` as the console's frames, as the host sends them. */
static void clc_layout(uiFrame_t const *list, uint32_t count) {
    static uint8_t data[4096];
    uiFrame_t const none = { 0 };
    sizeBuf_t msg = { .data = data + sizeof(uint32_t), .maxsize = sizeof(data) - sizeof(uint32_t) };
    FOR_LOOP(i, count) {
        MSG_WriteDeltaUIFrame(&msg, &none, list + i, true);
        MSG_WriteByte(&msg, 0);
    }
    MSG_WriteLong(&msg, 0), MSG_WriteShort(&msg, 0);
    memcpy(data, &msg.cursize, sizeof(uint32_t)); /* the parser keeps a layout behind its size */
    SCR_ClearLayer(data, LAYER_CONSOLE);
    T_EQ(SCR_NumFrames(), count + 1);
}

/* A panel without a height is as high as what it holds, here one row. The two rows below it hang on each other. */
TEST(client_layout, rows_that_hang_on_each_other_end) {
    uiFrame_t rows[4] = {
        { .number = 1, .flags.type = FT_FRAME, .points.y[FPP_MAX] = clc_on(0, FPP_MAX, 0) },
        { .number = 2, .parent = 1, .flags.type = FT_FRAME, .size.height = 0.1f, .points.y[FPP_MIN] = clc_on(1, FPP_MIN, 0) },
        { .number = 3, .parent = 1, .flags.type = FT_FRAME, .size.height = 0.1f, .points.y[FPP_MIN] = clc_on(4, FPP_MIN, 0) },
        { .number = 4, .parent = 1, .flags.type = FT_FRAME, .size.height = 0.1f, .points.y[FPP_MIN] = clc_on(3, FPP_MIN, 0) },
    };
    clc_layout(rows, 4);
    T_FEQ(SCR_Frame(1)->size.height, 0.1f, 0.0001f);
    rows[3].points.y[FPP_MIN].relativeTo = 4; /* and one that hangs on itself */
    clc_layout(rows, 4);
    T_FEQ(SCR_Frame(1)->size.height, 0.1f, 0.0001f);
    FOR_LOOP(i, SCR_NumFrames()) SCR_LayoutRect(SCR_Frame(i));
    SCR_Clear(NULL);
}

/* Two frames that hold each other are held by no panel. */
TEST(client_layout, frames_that_hold_each_other_end) {
    uiFrame_t const frames[] = {
        { .number = 1, .flags.type = FT_FRAME, .points.y[FPP_MAX] = clc_on(0, FPP_MAX, 0) },
        { .number = 2, .parent = 3, .flags.type = FT_FRAME, .size.height = 0.1f },
        { .number = 3, .parent = 2, .flags.type = FT_FRAME, .size.height = 0.1f },
        { .number = 4, .parent = 4, .flags.type = FT_FRAME, .size.height = 0.1f },
    };
    clc_layout(frames, 4);
    T_FEQ(SCR_Frame(1)->size.height, 0, 0.0001f);
    FOR_LOOP(i, SCR_NumFrames()) SCR_LayoutRect(SCR_Frame(i));
    SCR_Clear(NULL);
}

/* A box that grows with its content asks of each frame whether all its points lead to the box's top. Each row here has
 * three, all on the row before, and ends 0.01 below that row's end. */
TEST(client_layout, a_long_chain_of_rows_is_followed_once) {
    uiFrame_t rows[CLC_CHAIN] = { { .number = 1, .flags.type = FT_FRAME, .size.height = 0.05f,
                                    .points.y[FPP_MIN] = clc_on(0, FPP_MIN, 0) } };
    rows[0].flagsvalue |= UIFLAG_SIZE_TO_CONTENT;
    for (uint32_t i = 1; i < CLC_CHAIN; i++) {
        rows[i] = (uiFrame_t){ .number = i + 1, .parent = 1, .flags.type = FT_FRAME, .size.height = 0.01f };
        FOR_LOOP(point, FPP_COUNT) rows[i].points.y[point] = clc_on(i, FPP_MIN, 0.02f);
    }
    clc_layout(rows, CLC_CHAIN);
    T_FEQ(SCR_LayoutRect(SCR_Frame(1))->h, CLC_CHAIN * 0.01f, 0.001f);
    T_FEQ(SCR_LayoutRect(SCR_Frame(CLC_CHAIN))->y + 0.01f, CLC_CHAIN * 0.01f, 0.001f);

    /* The last row hung on the row before it and on itself is no content: the box ends with the rest. */
    rows[CLC_CHAIN - 1].points.y[FPP_MID].relativeTo = CLC_CHAIN;
    clc_layout(rows, CLC_CHAIN);
    T_FEQ(SCR_LayoutRect(SCR_Frame(1))->h, (CLC_CHAIN - 1) * 0.01f, 0.001f);
    SCR_Clear(NULL);
}
