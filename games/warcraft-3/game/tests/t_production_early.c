#ifdef BZ_TESTS
#include "t_utils.h"
#include "ai/bot_trainer.h"

/* #2342. A computer's production that 1.29.2 finishes ahead of the pass it is due on, and the same one begun at another
 * second, which it finishes after that pass. Which is which: docs/games/warcraft-3/tick-clock.md. */

static edict_t *pe_building(void) {
    setup_test_world();
    edict_t *building = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    building->s.flags |= EF_BUILDING;
    building->runtime.flags |= UNIT_BALANCE_BUILDING;
    building->s.player = 2;
    building->stand = unit_stand;
    game.clients[2].jass.controller = 1;
    level.time = 0;
    T_ASSERT(G_BotStart(&game.clients[2].ps, "test_idle.ai", BOT_MELEE));
    return building;
}

static void pe_end(void) {
    G_BotStop(2);
    game.clients[2].jass.controller = 0;
    reset_entities();
}

/* Whether a Keep begun at `start` (s) stands when the scripts of the frame it is due in run. */
static bool pe_keep_stands(uint32_t start, uint32_t early, bool paused) {
    edict_t *hall = pe_building();
    research_t *study = G_AddResearch(hall);
    study->upgrade = MAKEFOURCC('h','k','e','e');
    study->duration = 140.0f;
    study->progress = 139.9f - early * 0.1f;
    level.time = (start + 140) * 1000 - early * FRAMETIME;
    if (paused) G_SetUnitFlag(hall, UNIT_FLAG_PAUSED, true);
    G_BotFinishProduction();
    bool const stands = !G_BuildingUpgradeActive(hall);
    pe_end();
    return stands;
}

/* The Castle begun at 151 s was done 3.7 ms before its second, the Keep begun at 6 s 0.4 ms after it. */
TEST(wc3_production_early, an_upgrade_ends_on_the_measured_side_of_the_pass) {
    T_ASSERT(pe_keep_stands(151, 0, false));
    T_ASSERT(!pe_keep_stands(6, 0, false));
    T_ASSERT(!pe_keep_stands(151, 1, false)); /* a frame before it is due */
    T_ASSERT(!pe_keep_stands(151, 0, true));
}

/* The fourth 60 s research, begun at 151 s, ended 4.7 ms before its second and the first, begun at 1 s, 4.7 ms after. */
static bool pe_research_done(uint32_t start, uint32_t items) {
    edict_t *smith = pe_building(), *queued[2] = { NULL };
    uint32_t const upgrade = MAKEFOURCC('R','h','m','e');
    G_SetPlayerTechResearched(G_GetPlayerClientByNumber(2), upgrade, 0); /* the case before this one's */
    FOR_LOOP(i, items) {
        edict_t *item = queued[i] = G_Spawn();
        research_t *study = G_AddResearch(item);
        item->s.player = smith->s.player;
        G_SetUnitFlag(item, UNIT_FLAG_TRAINING, true);
        study->upgrade = upgrade;
        study->level = 1 + i;
        study->duration = 60.0f;
        study->progress = i ? 0 : 59.9f;
    }
    smith->build = queued[0];
    queued[0]->build = queued[1];
    TrainSetBuildMove(smith);
    level.time = (start + 60) * 1000;
    G_BotFinishProduction();
    bool const done = G_GetPlayerTechResearchedLevel(G_GetPlayerClientByNumber(2), upgrade) == 1;
    pe_end();
    return done;
}

TEST(wc3_production_early, a_research_ends_on_the_measured_side_of_the_pass) {
    T_ASSERT(pe_research_done(151, 1));
    T_ASSERT(!pe_research_done(1, 1));
    T_ASSERT(!pe_research_done(151, 2)); /* the next one would gain a step in the frame it starts */
}
#endif
