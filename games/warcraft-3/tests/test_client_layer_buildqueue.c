/* test_client_layer_buildqueue.c — FT_BUILDQUEUE keeps the bar full when cl.time reaches endtime
 * instead of leaving a freshly decoded bar at 0.0, and keeps paused slots active (#2785). */
#include "test.h"
#include "client/client.h"
#include "client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void SCR_LayoutUpdateTooltip(handle_t layout);
void test_client_stubs_init(void);

static uint32_t bqc_drawn_images[16];
static float bqc_drawn_uv_w[16];
static uint32_t bqc_drawn_count;

static void bqc_draw_image(texture_t const *tex, rect_t const *screen, rect_t const *uv, color32_t color) {
    (void)screen, (void)color;
    if (bqc_drawn_count < 16) {
        bqc_drawn_images[bqc_drawn_count] = (uint32_t)(uintptr_t)tex;
        bqc_drawn_uv_w[bqc_drawn_count] = uv ? uv->w : 0.0f;
        bqc_drawn_count++;
    }
}

static void bqc_run_queue(uiBuildQueueItem_t const *items, uint32_t count) {
    uint8_t msg_buf[1024];
    uint8_t qbuf[sizeof(uiBuildQueue_t) + sizeof(uiBuildQueueItem_t) * 4];
    sizeBuf_t sb;
    uiFrame_t empty = { 0 };
    uiFrame_t timer = { .number = 1, .flags.type = FT_SIMPLESTATUSBAR, .tex.index = 1, .value = 0.0f };
    uiFrame_t first = { .number = 2, .flags.type = FT_TEXTURE, .tex.index = 0 };
    uiFrame_t queue_frame = { .number = 3, .flags.type = FT_BUILDQUEUE };
    uiBuildQueue_t *q = (uiBuildQueue_t *)qbuf;
    uint32_t const qsize = (uint32_t)(sizeof(uiBuildQueue_t) + sizeof(uiBuildQueueItem_t) * count);

    memset(qbuf, 0, sizeof(qbuf));
    q->buildtimer = 1;
    q->firstitem = 2;
    q->itemoffset = 0.03f;
    q->numitems = count;
    FOR_LOOP(i, count) q->items[i] = items[i];

    SZ_Init(&sb, msg_buf, sizeof(msg_buf));
    MSG_WriteByte(&sb, LAYER_INFOPANEL);
    uiFrame_t frames[3] = { timer, first, queue_frame };
    FOR_LOOP(i, 3) {
        frames[i].size.width = frames[i].size.height = 0.04f;
        frames[i].tex.coord[1] = frames[i].tex.coord[3] = 0xff;
        frames[i].color = COLOR32_WHITE;
        frames[i].points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MIN);
        frames[i].points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MIN);
        MSG_WriteDeltaUIFrame(&sb, &empty, &frames[i], true);
        if (i == 2) {
            MSG_WriteByte(&sb, (int)qsize);
            SZ_Write(&sb, qbuf, qsize);
        } else {
            MSG_WriteByte(&sb, 0);
        }
    }
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
    bqc_drawn_count = 0;
    SCR_ClearLayer(cl.layout[LAYER_INFOPANEL], LAYER_INFOPANEL);
    SCR_LayoutUpdateTooltip(cl.layout[LAYER_INFOPANEL]);
    SCR_LayoutDrawOverlay(cl.layout[LAYER_INFOPANEL]);
}

static bool bqc_find_draw(uint32_t image, float *uv_w_out) {
    FOR_LOOP(i, bqc_drawn_count) {
        if (bqc_drawn_images[i] == image) {
            if (uv_w_out) *uv_w_out = bqc_drawn_uv_w[i];
            return true;
        }
    }
    return false;
}

TEST(client_screen, buildqueue_clamps_to_full_when_clock_reaches_endtime) {
    uiBuildQueueItem_t item = { .image = 5, .starttime = 1000, .endtime = 5000, .progress = 1.0f };
    float bar_uv = -1.0f;

    test_client_stubs_init();
    cl.pics[1] = (texture_t *)(uintptr_t)1;
    cl.pics[5] = (texture_t *)(uintptr_t)5;
    re.DrawImage = bqc_draw_image;
    cl.time = 5500; /* past endtime on a freshly received layout whose buildtimer starts at 0.0 */
    bqc_run_queue(&item, 1);

    T_ASSERT(bqc_find_draw(1u, &bar_uv));
    T_FEQ(bar_uv, 1.0f, 0.001f);
    T_ASSERT(bqc_find_draw(5u, NULL));
}

/* Fix: helpers bring a building site further on than a young game is old. Its bar began before time 0, and the client
 * took that start, which has wrapped, for one still to come: the bar was empty. */
TEST(client_screen, buildqueue_counts_from_a_start_before_the_game) {
    uiBuildQueueItem_t item = { .image = 5, .starttime = 12000u - 30000u, .endtime = 82000, .progress = 0.3f };
    float bar_uv = -1.0f;

    test_client_stubs_init();
    cl.pics[1] = (texture_t *)(uintptr_t)1;
    cl.pics[5] = (texture_t *)(uintptr_t)5;
    re.DrawImage = bqc_draw_image;
    cl.time = 12000;
    bqc_run_queue(&item, 1);
    T_ASSERT(bqc_find_draw(1u, &bar_uv));
    T_FEQ(bar_uv, 0.3f, 0.005f);
    cl.time = 32000;
    bqc_run_queue(&item, 1);
    T_ASSERT(bqc_find_draw(1u, &bar_uv));
    T_FEQ(bar_uv, 0.5f, 0.005f);
}

TEST(client_screen, buildqueue_paused_head_keeps_waiting_slots_visible) {
    uiBuildQueueItem_t items[2] = {
        { .image = 3, .flags = UI_BUILDQUEUE_ITEM_PAUSED, .starttime = 1000, .endtime = 3000, .progress = 0.4f },
        { .image = 4, .starttime = 3000, .endtime = 6000, .progress = 0.0f },
    };
    float bar_uv = -1.0f;

    test_client_stubs_init();
    cl.pics[1] = (texture_t *)(uintptr_t)1;
    cl.pics[3] = (texture_t *)(uintptr_t)3;
    cl.pics[4] = (texture_t *)(uintptr_t)4;
    re.DrawImage = bqc_draw_image;
    cl.time = 4000; /* past paused head's endtime while waiting item 1 is still queued */
    bqc_run_queue(items, 2);

    T_ASSERT(bqc_find_draw(1u, &bar_uv));
    T_FEQ(bar_uv, 0.4f, 0.001f);
    T_ASSERT(bqc_find_draw(3u, NULL));
    T_ASSERT(bqc_find_draw(4u, NULL));
}
