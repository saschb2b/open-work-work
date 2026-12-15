#ifdef BZ_TESTS
#include "t_utils.h"

extern void ai_train_build(edict_t *ent);

static void tpo_check(cstring_t building, cstring_t trainee, bool remove_producer) {
    UnitProfile_t profile = { .trains = trainee };
    UnitBalance_t balance = { .buildTime = 1 };
    vec2_t point = {512, 128};
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n integer seen = 0\n boolean retire = false\nendglobals\n"
        "function retireProducer takes nothing returns nothing\n  set retire = true\nendfunction\n"
        "function onPoint takes nothing returns nothing\n"
        "  set seen = seen + GetIssuedOrderId()\nendfunction\n"
        "function onFinish takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  if retire then\n    call RemoveUnit(GetTriggerUnit())\n  endif\n"
        "  call TriggerRegisterUnitEvent(t, GetTrainedUnit(), ConvertUnitEvent(76))\n"
        "  call TriggerAddAction(t, function onPoint)\nendfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(seen == 851970, \"first point order\")\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)\n"
        "  call TriggerAddAction(t, function onFinish)\nendfunction\n"));
    if (remove_producer) {
        jass_pushfunction(level.vm, jass_functionbyname(level.vm, "retireProducer"));
        jass_call(level.vm, 0);
    }
    edict_t *producer = alloc_test_unit(FS_SLKKey(building), 0, 0);
    edict_t *unit = alloc_test_unit(FS_SLKKey(trainee), 0, 0);
    producer->data.UnitProfile = &profile;
    producer->s.player = unit->s.player = 0;
    producer->svflags |= SVF_MONSTER;
    producer->health.value = producer->health.max_value = 100;
    producer->collision = 64;
    producer->stand = unit_stand;
    producer->build = unit;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 100;
    unit->collision = 16;
    unit->stand = unit_stand;
    unit->data.UnitBalance = &balance;
    G_SetUnitFlag(unit, UNIT_FLAG_TRAINING, true);
    unit->s.renderfx |= RF_HIDDEN;
    T_ASSERT(G_SetRallyPoint(producer, &point));
    ai_train_build(producer);
    if (remove_producer) {
        T_ASSERT(!producer->inuse || G_IsDeferredFree(producer));
        T_EQ(G_GetCurrentOrderId(unit), 0u);
        return;
    }
    T_NOT_NULL(unit->goalentity);
    T_EQ(G_GetCurrentOrderId(unit), 851970u);
    T_NULL(G_GetIssuedOrderTarget(unit));
    G_RunEventsNow();
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "verify"));
    jass_call(level.vm, 0);
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    T_ASSERT(unit_issueorder(unit, "smart", &point));
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("smart"));
}

TEST(wc3_training_point_order, trained_worker_and_footman_receive_one_unnamed_order) {
    tpo_check("htow", "hpea", false);
    tpo_check("hbar", "hfoo", false);
}

TEST(wc3_training_point_order, finish_callback_removing_producer_stops_handoff) {
    tpo_check("htow", "hpea", true);
}
#endif
