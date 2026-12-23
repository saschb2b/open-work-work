#ifndef UI_COMMAND_GRID_H
#define UI_COMMAND_GRID_H

#include "command_card.h"
#include "ui_constants.h"

/* The native command grid's top-left corner and pitch, in canvas units. The HUD writes the anchors and the
 * controller reads them back before the widescreen layout stretches the root. 1.29.2's own numbers, to a tenth of a
 * pixel at 1600x1200 (#2948, #3353, tools/parity/probes/input-card-grid.j). The buttons were 0.039 with a picture 0.925 of
 * that, 0.0434 and 0.044 apart, so the picture was three pixels small at 1024x768 and stood up to three too high. */
#define UI_COMMAND_SIZE 0.038f // canvas units, a button's side, which its picture fills; HUD writer and tests
static vec2_t const ui_grid_origin = { 0.618125f, 0.4690f }, ui_grid_pitch = { 0.043625f, 0.0430f };

static inline vec2_t UI_CommandPosition(int col, int row) {
    return (vec2_t){ ui_grid_origin.x + col * ui_grid_pitch.x, ui_grid_origin.y + row * ui_grid_pitch.y };
}

/* One-based, row major. Classic buttons anchor left, the wide HUD anchors the same button by its right edge.
 * A screen-space x would change the slot with the aspect ratio. Only accept the wire's rounding error. */
static inline int UI_CommandSlot(uiFrame_t const *frame) {
    uiFramePoint_t const *x = frame->points.x, *y = frame->points.y;
    if (!y[FPP_MIN].used || (!x[FPP_MIN].used && !x[FPP_MAX].used)) return 0;
    float const left = x[FPP_MIN].used ? x[FPP_MIN].offset / UI_FRAMEPOINT_SCALE :
        UI_BASE_WIDTH + x[FPP_MAX].offset / UI_FRAMEPOINT_SCALE - frame->size.width;
    float const top = -y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE;
    int const col = lroundf((left - ui_grid_origin.x) / ui_grid_pitch.x);
    int const row = lroundf((top - ui_grid_origin.y) / ui_grid_pitch.y);
    if (col < 0 || col >= COMMAND_CARD_COLUMNS || row < 0 || row >= COMMAND_CARD_ROWS) return 0;
    vec2_t const pos = UI_CommandPosition(col, row);
    float const epsilon = 2.0f / UI_FRAMEPOINT_SCALE;
    if (fabsf(pos.x - left) > epsilon || fabsf(pos.y - top) > epsilon) return 0;
    return 1 + row * COMMAND_CARD_COLUMNS + col;
}

#endif
