#ifdef BZ_TESTS
/*
 * t_world_fog_boundary.c - EnableWorldFogBoundary switches 1.29.2's boundary tint (ground outside the playable area
 * drawn dark, UI\MiscData.txt [FogOfWar] BoundaryTerrain; issue #1676) off and back on, as CinematicModeBJ does around
 * a cinematic. The game authors it for the view as RDF_NOFOGBOUNDARY; under GetLocalPlayer only that player's view.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

static uint32_t wfb_flagged(void) {
    uint32_t count = 0;
    FOR_LOOP(i, game.max_clients) count += !!(game.clients[i].ps.rdflags & RDF_NOFOGBOUNDARY);
    return count;
}

TEST(wc3_world_fog_boundary, native_turns_the_tint_off_and_on) {
    setup_test_world();
    T_ASSERT(game.max_clients > 1);
    FOR_LOOP(i, game.max_clients) game.clients[i].ps.rdflags &= ~RDF_NOFOGBOUNDARY;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  call EnableWorldFogBoundary(false)\n"
                           "endfunction\n"));
    T_EQ(wfb_flagged(), game.max_clients);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  call EnableWorldFogBoundary(true)\n"
                           "endfunction\n"));
    T_EQ(wfb_flagged(), 0);
}

TEST(wc3_world_fog_boundary, local_player_scopes_the_switch) {
    setup_test_world();
    T_ASSERT(game.max_clients > 1);
    FOR_LOOP(i, game.max_clients) game.clients[i].ps.rdflags &= ~RDF_NOFOGBOUNDARY;
    currentplayer = &game.clients[1].ps;
    bool const ran = run_test_jass("function main takes nothing returns nothing\n  call EnableWorldFogBoundary(false)\n"
                                   "endfunction\n");
    currentplayer = NULL;
    T_ASSERT(ran);
    T_EQ(wfb_flagged(), 1);
    T_ASSERT(game.clients[1].ps.rdflags & RDF_NOFOGBOUNDARY);
    game.clients[1].ps.rdflags &= ~RDF_NOFOGBOUNDARY;
}
#endif
