/*
 * g_board_layout.c — when 1.29.2 lays the multiboard and leaderboard out beside timer dialogs (#485,
 * docs/games/warcraft-3/multiboard-and-texttag.md#boards-and-timer-dialogs).
 *
 * Retail lays a board out on the frame after its first display and again whenever a timer dialog its viewer saw is
 * hidden or destroyed. A first layout while the viewer sees a dialog, even one the same script showed after the
 * board, collapses the board to an empty frame at the dialog row's left end, so it is not drawn until such a
 * relayout; a relayout while another dialog still shows hangs the boards below the dialog row. Showing a dialog lays
 * nothing out: it overlaps boards already drawn.
 */

#include "g_local.h"

/* The client slots whose players are in `players`: dialog masks hold player numbers, board masks client slots. */
static uint32_t PlayerSlots(uint32_t players) {
    uint32_t slots = 0;
    FOR_LOOP(i, MIN((uint32_t)game.max_clients, (uint32_t)MAX_CLIENTS))
        if (game.clients[i].ps.number < 32 && (players & (1u << game.clients[i].ps.number))) slots |= 1u << i;
    return slots;
}

/* Client slots that see at least one timer dialog. */
static uint32_t TimerDialogSlots(void) {
    uint32_t players = 0;
    FOR_LOOP(i, MAX_TIMERDIALOGS) if (level.timer_dialogs[i].inuse) players |= level.timer_dialogs[i].visible_clients;
    return PlayerSlots(players);
}

/* Lays out every displayed board for the client slots in `slots`. */
static void LayOutBoards(uint32_t slots) {
    FOR_LOOP(i, MAX_MULTIBOARDS) {
        multiboard_t *board = &level.multiboards[i];
        if (board->inuse) board->laid_out_clients |= board->displayed_clients & slots;
    }
    FOR_LOOP(i, ARRAY_COUNT(level.leaderboards)) {
        leaderboard_t *board = level.leaderboards[i];
        if (board->inuse) board->laid_out_clients |= board->displayed_clients & slots;
    }
}

/* A displayed board not laid out with a dialog showing is one displayed since the last frame, or one that waits for
 * the dialog: every hide lays waiting boards out (G_TimerDialogsHidden), so only the first kind meets no dialog here.
 * Its viewer's layer is already dirty from the display. */
void G_LayOutDisplayedBoards(void) { LayOutBoards(~TimerDialogSlots()); }

void G_TimerDialogsHidden(uint32_t players) {
    uint32_t const slots = PlayerSlots(players), timer = TimerDialogSlots();
    if (!slots) return;
    LayOutBoards(slots);
    level.boards_below_timer_clients = (level.boards_below_timer_clients & ~slots) | (slots & timer);
    level.multiboard_dirty_clients |= slots;
    level.leaderboard_dirty_clients |= slots;
}
