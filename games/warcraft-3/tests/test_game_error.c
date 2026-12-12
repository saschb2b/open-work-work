/*
 * test_game_error.c - the game module's error import is Quake 2's: gi.error (PF_error, server/sv_game.c) raises
 * Com_Error(ERR_DROP, "Game Error: %s") and never returns (docs/architecture/runtime.md#errors). It used to print and
 * return, so a game caller ran on with the state it had just refused (issue #479). These run in openwarcraft3-tests,
 * where the real import and game module are linked, and arm the frame a drop unwinds to, as Main_Frame or the server
 * thread's frame does.
 */
#include "server/server.h"
#include "shared/test.h"

void G_TestRestoreUnplacedDestructable(void); /* games/warcraft-3/game/tests/t_game_error.c */

static void raise_pool_error(void) { PF_error("WC3 pool %s exhausted", "food"); }

/* Run fn under an armed frame: what setjmp returned (0 if the error came back) and whether fn's caller ran on. */
static int game_error_catch(void (*fn)(void), bool *after) {
    jmp_buf frame;
    int volatile caught;
    *after = false;
    com_abortframe = &frame;
    if (!(caught = setjmp(frame))) {
        fn();
        *after = true; /* NOTREACHED with the fix; the old PF_error returned here */
    }
    com_abortframe = NULL;
    return caught;
}

/* The import drops the session with Quake 2's "Game Error: " prefix, the text the menu's disconnect screen shows. */
TEST(game_error, the_import_drops_the_session) {
    bool after;
    T_EQ(game_error_catch(raise_pool_error, &after), ERR_DROP + 1);
    T_ASSERT(!after);
    T_STREQ(com_errormsg, "Game Error: WC3 pool food exhausted");
}

/* A save whose destructable lost its map placement used to report and then apply the destructable's pathing anyway;
 * the load now ends at the error, through the import the game module really holds. */
TEST(game_error, a_load_missing_a_destructable_placement_stops_at_the_error) {
    bool after;
    T_EQ(game_error_catch(G_TestRestoreUnplacedDestructable, &after), ERR_DROP + 1);
    T_ASSERT(!after);
    T_STREQ(com_errormsg, "Game Error: WC3 LoadGame: missing destructable placement 57005 LTlt");
}
