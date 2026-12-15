#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_training_io.h"

/* 1.29.2 counts a script-hidden Footman, but neither a trainee nor the unit behind it in the queue.
 * Both the owner filter and the unfiltered type query must see each unit when it finishes. */
TEST(wc3_group_enum, queued_units_only_join_their_owner_and_type_at_train_finish) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer visits = 0\n"
        "  integer finished = 0\n"
        "endglobals\n"
        "function Visit takes nothing returns boolean\n"
        "  if GetUnitTypeId(GetFilterUnit()) == 'hfoo' then\n"
        "    set visits = visits + 1\n"
        "  endif\n"
        "  return true\n"
        "endfunction\n"
        "function Count takes nothing returns nothing\n"
        "  set visits = visits + 1\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  set visits = 0\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(0), Filter(function Visit))\n"
        "  call BJassAssert(visits == finished + 1, \"owner visits \" + I2S(visits))\n"
        "  set visits = 0\n"
        "  call GroupEnumUnitsOfType(g, \"footman\", null)\n"
        "  call ForGroup(g, function Count)\n"
        "  call BJassAssert(visits == finished + 1, \"type visits \" + I2S(visits))\n"
        "  call DestroyGroup(g)\n"
        "endfunction\n"
        "function Finish takes nothing returns nothing\n"
        "  set finished = finished + 1\n"
        "  call Check()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call ShowUnit(CreateUnit(Player(0), 'hfoo', 400., 0., 0.), false)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)\n"
        "  call TriggerAddAction(t, function Finish)\n"
        "  call Check()\n"
        "endfunction\n"));
    UnitProfile_t const profile = { .trains = "hfoo" };
    edict_t *bar = SP_SpawnAtLocationNoBirth(FS_SLKKey("hbar"), 0, &MAKE(vec2_t, 0, 0));
    T_NOT_NULL(bar);
    bar->data.UnitProfile = &profile;
    G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    struct game_import saved = training_mute_hud();
    FOR_LOOP(i, 2) T_ASSERT(SP_TrainUnit(bar, FS_SLKKey("hfoo")));
    jass_callbyname(level.vm, "Check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 2) {
        T_NOT_NULL(bar->build);
        G_SetHealth(bar->build, bar->build->health.max_value);
        globals.RunFrame();
        G_RunEventsNow();
        T_ASSERT(!jass_rterror_pending(level.vm));
    }
    T_NULL(bar->build);
    gi = saved;
    jass_callbyname(level.vm, "Check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    reset_entities();
}
#endif
