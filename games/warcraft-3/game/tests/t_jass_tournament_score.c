#ifdef BZ_TESTS
#include "t_utils.h"
#include "session/tournament_score.h"

TEST(wc3_jass_tournament_score, construction_counts_but_queued_units_wait) {
    setup_test_world();
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    edict_t *worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 512, 0);
    hall->s.player = worker->s.player = 0;
    G_AddConstruction(hall);
    G_SetUnitFlag(worker, UNIT_FLAG_TRAINING, true);
    T_EQ(G_TournamentScore(0), 590);
    G_SetUnitFlag(worker, UNIT_FLAG_TRAINING, false);
    T_EQ(G_TournamentScore(0), 665);
}

TEST(wc3_jass_tournament_score, value_follows_live_ownership_and_hero_experience) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local player q = Player(1)\n"
        "  local unit u = CreateUnit(p,'hpea',0,0,0)\n"
        "  local unit b = CreateUnit(p,'htow',512,0,0)\n"
        "  local unit h = CreateUnit(p,'Hpal',0,512,0)\n"
        "  call BJassAssert(GetTournamentScore(null) == 0, \"null player\")\n"
        "  call BJassAssert(GetTournamentScore(q) == 0, \"empty seat\")\n"
        "  call BJassAssert(GetTournamentScore(p) == 665, \"75 worker + 385 gold + 205 lumber\")\n"
        "  call SetHeroXP(h,537,false)\n"
        "  call SetPlayerState(p,PLAYER_STATE_RESOURCE_GOLD,1200)\n"
        "  call ShowUnit(u,false)\n"
        "  call BJassAssert(GetTournamentScore(p) == 1202, \"raw XP, hidden worker and no bank\")\n"
        "  call SetUnitOwner(h,q,true)\n"
        "  call SetUnitOwner(b,q,true)\n"
        "  call BJassAssert(GetTournamentScore(p) == 75, \"former owner\")\n"
        "  call BJassAssert(GetTournamentScore(q) == 1127, \"new owner\")\n"
        "  call KillUnit(h)\n"
        "  call BJassAssert(GetTournamentScore(q) == 590, \"dead hero\")\n"
        "  call KillUnit(b)\n"
        "  call BJassAssert(GetTournamentScore(q) == 0, \"destroyed hall\")\n"
        "  call RemoveUnit(u)\n"
        "  call BJassAssert(GetTournamentScore(p) == 75, \"removal pending\")\n"
        "endfunction\n"));
    G_RunDeferredFrees();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetTournamentScore(Player(0)) == 0, \"removed worker\")\n"
        "endfunction\n"));
}
#endif
