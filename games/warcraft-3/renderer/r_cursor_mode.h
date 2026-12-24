/* r_cursor_mode.h — which of 1.29.2's cursor modes shows: from the pointer's state, what lies under it and the edge of
 * the screen it pushes. r_game.c maps the mode to the model's animation and its colour. */
#ifndef WC3_RENDERER_CURSOR_MODE_H
#define WC3_RENDERER_CURSOR_MODE_H

#include "renderer/r_local.h"
#include "games/warcraft-3/common/cursor.h"

/* Over a mine and an item the pointer does not say what the ring under them says (#3091, filmed with
 * tools/parity/probes/input-hover-label.j and input-hover-mines.txt). A free pointer is yellow over every mine, your own
 * and an enemy's alike; ours was green and red there. With Move, Patrol or Attack armed the crosshair stays the plain
 * one of open ground over a mine and an item; ours gave it a ring. Gather takes mines, so its crosshair keeps one. */
static inline wc3CursorMode_t R_ResolveCursorMode(drawCursor_t const *cursor) {
    static wc3CursorMode_t const scroll[3][3] = {
        {WC3_CURSOR_SCROLL_UP_LEFT, WC3_CURSOR_SCROLL_UP, WC3_CURSOR_SCROLL_UP_RIGHT},
        {WC3_CURSOR_SCROLL_LEFT, WC3_CURSOR_NORMAL, WC3_CURSOR_SCROLL_RIGHT},
        {WC3_CURSOR_SCROLL_DOWN_LEFT, WC3_CURSOR_SCROLL_DOWN, WC3_CURSOR_SCROLL_DOWN_RIGHT},
    };
    /* CSignalMode locks the owner until exit; neither hover nor scroll replaces it. */
    if (cursor->interaction == WC3_POINTER_SIGNALING) return WC3_CURSOR_SIGNAL;
    if (cursor->scroll.x || cursor->scroll.y)
        return scroll[1 - (cursor->scroll.y > 0) + (cursor->scroll.y < 0)]
                     [1 + (cursor->scroll.x > 0) - (cursor->scroll.x < 0)];
    if (cursor->interaction == WC3_POINTER_HOLDING) return WC3_CURSOR_HOLD_ITEM;
    bool const target = cursor->interaction == WC3_POINTER_TARGETING;
    bool const passed = target && (cursor->loose || (cursor->source && !cursor->scenery));
    if (!cursor->hover || passed) return target ? WC3_CURSOR_TARGET : WC3_CURSOR_NORMAL;
    wc3CursorMode_t const selection = cursor->source ? WC3_CURSOR_SELECT_YELLOW :
        cursor->hostile ? WC3_CURSOR_SELECT_RED :
        cursor->friendly ? WC3_CURSOR_SELECT_GREEN : WC3_CURSOR_SELECT_YELLOW;
    return (wc3CursorMode_t)(selection + (target ? WC3_CURSOR_TARGET : 0));
}

#endif
