/* The local performance overlay measures rendered frames, independent of server ticks and com_profile. */
#include "client.h"
#include <inttypes.h>

#define FPS_SAMPLE_MS 500 // milliseconds; refresh twice a second so the numbers stay readable
#define FPS_GLYPH 8 // pixels; DrawString uses the renderer's square system font
#define FPS_STEP 12 // pixels; leave four pixels between text rows

/* The screen retains one completed timing sample while accumulating the next. Times are in milliseconds. */
typedef struct {
    uint32_t elapsed, frames, slowest;
} fpsSample_t;

/* DrawString takes pixels, DrawFill takes scene units. Keep the text legible over light terrain. */
static void SCR_DrawFPSLines(char const lines[][96], int count) {
    uiCanvas_t const *canvas = CL_Canvas();
    size2_t const size = canvas->window;
    if (!size.width || !size.height) return;
    int const y = MAX(0, (int)size.height - count * FPS_STEP);
    int width = 0;
    for (int i = 0; i < count; i++) width = MAX(width, (int)strlen(lines[i]) * FPS_GLYPH);
    float const dx = canvas->scene.w / size.width, dy = canvas->scene.h / size.height;
    rect_t const box = { 6 * dx, (y - 3) * dy, (width + 8) * dx, (count * FPS_STEP + 2) * dy };
    re.DrawFill(&box, MAKE(color32_t, 0, 0, 0, 175));
    for (int i = 0; i < count; i++) re.DrawString(10, y + i * FPS_STEP, lines[i]);
}

/* Sample before drawing the overlay so the selected level never counts its own draw calls. */
void SCR_DrawFPS(uint32_t msec) {
    static fpsSample_t sample, pending;
    int const mode = Cvar_Integer("scr_showfps", 0);
    if (mode < 1 || mode > 3) {
        sample = pending = (fpsSample_t){0};
        return;
    }
    /* Once timing starts, count even frames that share a tick on the millisecond clock. */
    if (msec || sample.frames) {
        pending.frames++;
        pending.elapsed += msec;
        pending.slowest = MAX(pending.slowest, msec);
        if (!sample.frames || pending.elapsed >= FPS_SAMPLE_MS) sample = pending;
        if (pending.elapsed >= FPS_SAMPLE_MS) pending = (fpsSample_t){0};
    }

    char lines[3][96] = { "FPS --" };
    if (sample.frames) {
        double const avg = (double)sample.elapsed / sample.frames;
        snprintf(lines[0], sizeof(lines[0]), "FPS %.0f", 1000.0 / avg);
        if (mode >= 2) {
            frameStats_t const stats = re.GetFrameStats();
            size_t const n = strlen(lines[0]);
            snprintf(lines[0] + n, sizeof(lines[0]) - n, "  %.1f ms  Draw calls %" PRIu64, avg, stats.draws);
            if (mode == 3) {
                snprintf(lines[1], sizeof(lines[1]), "Vertices %" PRIu64 "  Triangles %" PRIu64, stats.vertices, stats.triangles);
                snprintf(lines[2], sizeof(lines[2]), "Instances %" PRIu64 "  Slowest %u ms", stats.instances, sample.slowest);
            }
        }
    }
    SCR_DrawFPSLines(lines, mode == 3 && sample.frames ? 3 : 1);
}
