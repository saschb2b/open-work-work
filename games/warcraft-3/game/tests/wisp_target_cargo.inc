TEST(wc3_wisp_mining_order, targeted_load_and_unload_publish_passenger_orders) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent);
    edict_t *miner = wmo_wisp(640, 512);
    edict_t *other = wmo_wisp(512, 640);
    T_ASSERT(G_IssueUnitTargetOrder(miner, "harvest", mine, false, miner->s.player));
    G_RunEventsNow();
    T_ASSERT(run_test_jass(
        "globals\n integer seq = 0\n unit holder\nendglobals\n"
        "function recordOrder takes nothing returns nothing\n"
        "  if GetIssuedOrderId() == 852043 and GetOrderTargetUnit() == holder then\n"
        "    set seq = seq*10 + 1\n"
        "  elseif GetIssuedOrderId() == 851972 then\n"
        "    set seq = seq*10 + 2\n"
        "  else\n    set seq = -100\n  endif\n"
        "endfunction\n"
        "function checkCargo takes unit m, unit a, unit b returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set holder = m\n"
        "  call TriggerRegisterUnitEvent(t, b, ConvertUnitEvent(77))\n"
        "  call TriggerRegisterUnitEvent(t, b, ConvertUnitEvent(75))\n"
        "  call TriggerAddAction(t, function recordOrder)\n"
        "  call BJassAssert(IssueTargetOrder(m, \"load\", b), \"load refused\")\n"
        "  call BJassAssert(seq == 12, \"expected Board then Stop\")\n"
        "  call DestroyTrigger(t)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, a, ConvertUnitEvent(75))\n"
        "  call TriggerAddAction(t, function recordOrder)\n"
        "endfunction\n"
        "function checkStop takes nothing returns nothing\n"
        "  call BJassAssert(seq == 122, \"expected miner Stop\")\nendfunction\n"
        "function main takes nothing returns nothing\nendfunction\n"));
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "checkCargo"));
    jass_pushlighthandle(level.vm, mine, "unit");
    jass_pushlighthandle(level.vm, miner, "unit");
    jass_pushlighthandle(level.vm, other, "unit");
    jass_call(level.vm, 3);
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    T_EQ(S_CargoTransportForUnit(other), mine);
    T_ASSERT(G_IssueTargetOrderById(mine, G_OrderId("unload"), miner));
    level.time += FRAMETIME;
    G_RunEntities();
    G_RunEventsNow();
    T_ASSERT(!S_CargoTransportForUnit(miner));
    T_EQ(S_CargoTransportForUnit(other), mine);
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "checkStop"));
    jass_call(level.vm, 0);
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    T_ASSERT(G_IssueTargetOrderById(mine, G_OrderId("unload"), miner)); /* not aboard: an event, nobody out (#3286) */
    T_EQ(S_CargoTransportForUnit(other), mine);
    T_ASSERT(G_IssueUnitTargetOrder(mine, "load", miner, false, mine->s.player));
    T_EQ(S_CargoTransportForUnit(miner), mine);
    T_EQ(G_GetCurrentOrderId(miner), 0u);
    wmo_end(rows, old);
}
