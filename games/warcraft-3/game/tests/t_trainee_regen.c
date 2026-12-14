#ifdef BZ_TESTS
/*
 * #1612: training progress is the trainee's life (skills/s_train.c fills health to max over bldtm), so life
 * regeneration finished units early. 1.29.2 on the Plunder Isle kit (buildlogq): the Altar's Paladin took 55.0 s,
 * Peasants 15.0 s and Footmen 20.0 s, their bldtm exactly; the engine took 49.4, 14.8 and 19.8 s, the missing time
 * being each unit's uhpr plus a Hero's Strength bonus over the training.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

#define TRG_BUILD_S 10 // seconds; the trainee's bldtm, a round number the test counts frames against
#define TRG_FRAMES_PER_S (1000 / FRAMETIME) // frames in one second of game time

/* Frames of the real loop, as the server runs them. */
static void trg_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

TEST(wc3_trainee_regen, a_unit_that_regenerates_still_trains_for_its_build_time) {
    int32_t const zero = 0, build = TRG_BUILD_S;
    float const life = 250.0f, unit_life = 1000.0f, regen = 50.0f; /* half a unit's life in its build time */
    unitModification_t trainer_mods[] = {
        { .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "h0TR" },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&life },
    };
    unitModification_t trainee_mods[] = {
        { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','l','u','m'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','f','o','o'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = (void *)&build },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&unit_life },
        { .modID = MAKEFOURCC('u','h','p','r'), .type = mod_real, .data = (void *)&regen },
        { .modID = MAKEFOURCC('u','h','r','t'), .type = mod_string, .data = "always" },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','T','B'), .numbeOfModifications = 2, .modifications = trainer_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','T','R'), .numbeOfModifications = 7, .modifications = trainee_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    edict_t *trainer = NULL;
    bool ok;

    reset_entities(); setup_test_world();
    mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local unit trainer = CreateUnit(Player(0), 'h0TB', 256.0, 192.0, 270.0)\n"
        "    call BJassAssert(IssueImmediateOrderById(trainer, 'h0TR'), \"the building trains\")\n"
        "endfunction\n");
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','T','B')) trainer = ent;
    T_ASSERT(ok);
    T_ASSERT(trainer != NULL);
    level.started = level.scriptsStarted = true;
    T_EQ(G_ProductionQueueCount(trainer), 1);

    /* With regeneration adding to the progress it finished in about two thirds of its build time. */
    trg_run(TRG_BUILD_S * TRG_FRAMES_PER_S - 5);
    T_EQ(G_ProductionQueueCount(trainer), 1);
    trg_run(10);
    T_EQ(G_ProductionQueueCount(trainer), 0);

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
}
#endif
