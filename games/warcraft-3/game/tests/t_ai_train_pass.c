#ifdef BZ_TESTS
#include "t_utils.h"

/* Training refreshes the HUD. The test server has no outgoing message buffer. */
static void atp_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void atp_unicast(edict_t *ent) { (void)ent; }

/* The fixture Footman takes 60 seconds. Give its copy the measured 20 and let the normal
 * frame loop run both the Barracks and the production script. Check the queue every frame. */
void test_train_passes(cstring_t script, uint32_t interval_ms) {
    static UnitProfile_t const profile = { .trains = "h0FP" };
    int32_t seconds = 20;
    unitModification_t mod = { .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = &seconds };
    unitData_t copy = { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','F','P'),
                        .numbeOfModifications = 1, .modifications = &mod };
    mapInfo_t info = { .num_userCreatedUnits = 1, .userCreatedUnits = &copy };
    player_t *player = &game.clients[2].ps;
    edict_t *bar = NULL;
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*unicast)(edict_t *) = gi.unicast;
    reset_entities();
    setup_test_world();
    InitUnitData();
    G_SetMapUnitOverrides(&info);
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 50000;
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call CreateUnit(Player(2), 'hbar', 640, 0, 0)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','b','a','r')) bar = ent;
    T_ASSERT(bar);
    bar->data.UnitProfile = &profile;
    bar->health.value = bar->health.max_value = 1200;
    level.started = level.scriptsStarted = true;
    gi.Write = atp_write;
    gi.unicast = atp_unicast;
    T_ASSERT(G_BotStart(player, script, BOT_MELEE));
    for (uint32_t ms = 0; ms <= 44000; ms += FRAMETIME) {
        level.time += FRAMETIME;
        globals.RunFrame();
        T_EQ(G_ProductionQueueCount(bar), ms % interval_ms < 20000 ? 1u : 0u);
    }
    G_BotStop(2);
    gi.Write = write;
    gi.unicast = unicast;
    G_SetMapUnitOverrides(NULL);
    reset_entities();
}

/* #1606. The next two-second pass starts another Footman. */
TEST(wc3_ai_train_pass, a_twenty_second_footman_leaves_a_pass_before_the_next_start) {
    test_train_passes("test_ai_train_pass.ai", 22000);
}
#endif
