#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static uiFrame_t captured;

static void capture_minimap(pfWriteType_t type, void const *value) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = value;
    if (frame->flags.type == FT_MINIMAP) captured = *frame;
}

/* minimap-inset.j (#1126), classic Human console on (4)Borderlands.w3m. Each point order
 * locates a pixel within the 8960 by 8960 playable area. Allow the frame point's wire precision. */
TEST(wc3_minimap_inset, picture_and_clicks_share_the_console_opening) {
    static struct {
        int width, height;
        float left, top, w, h;
        int x, y;
        float world_x, world_y;
    } const samples[] = {
        { 800, 600, 9.375f, 455, 139.375f, 138.125f, 113, 558, 2181.738f, -2201.484f },
        { 1280, 720, 171.25f, 546, 167.25f, 165.75f, 212, 587, -2296.921f, 2263.652f },
        { 1920, 1080, 256.875f, 819, 250.875f, 248.625f, 443, 1005, 2167.454f, -2223.107f },
    };
    __typeof__(gi.Write) old_write = gi.Write;
    gi.Write = capture_minimap;
    UI_WriteMinimapFrame();
    gi.Write = old_write;
    FOR_LOOP(i, sizeof(samples) / sizeof(*samples)) {
        float const scale = samples[i].height / 0.6f;
        float const margin = (samples[i].width - scale * 0.8f) / 2;
        float const left = margin + scale * captured.points.x[FPP_MIN].offset / UI_FRAMEPOINT_SCALE;
        float const top = -scale * captured.points.y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE;
        float const w = scale * captured.size.width, h = scale * captured.size.height;
        T_FEQ(left, samples[i].left, 0.06f);
        T_FEQ(top, samples[i].top, 0.06f);
        T_FEQ(w, samples[i].w, 0.01f);
        T_FEQ(h, samples[i].h, 0.01f);
        T_FEQ(8960 * (samples[i].x - left) / w - 4480, samples[i].world_x, 2.0f);
        T_FEQ(4480 - 8960 * (samples[i].y - top) / h, samples[i].world_y, 2.0f);
    }
}
#endif
