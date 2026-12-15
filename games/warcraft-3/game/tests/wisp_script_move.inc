TEST(wc3_wisp_mining_order, script_move_cannot_interrupt_boarded_harvest) {
    slkTestData_t *rows, *old;
    edict_t *parent;
    wmo_begin(&rows, &old);
    edict_t *mine = wmo_mine(&parent);
    edict_t *wisp = wmo_wisp(640, 512);
    T_ASSERT(G_IssueUnitTargetOrder(wisp, "harvest", mine, false, wisp->s.player));
    G_RunEventsNow();
    T_EQ(S_CargoTransportForUnit(wisp), mine);
    T_ASSERT(wisp->s.renderfx & RF_HIDDEN);
    T_ASSERT(run_test_jass(
        "globals\n integer moves = 0\nendglobals\n"
        "function onMove takes nothing returns nothing\n"
        "  set moves = moves + 1\n"
        "endfunction\n"
        "function testMove takes unit w, boolean boarded returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local boolean accepted\n"
        "  set moves = 0\n"
        "  call TriggerRegisterUnitEvent(t, w, ConvertUnitEvent(76))\n"
        "  call TriggerAddAction(t, function onMove)\n"
        "  set accepted = IssuePointOrder(w, \"move\", GetUnitX(w)+400, GetUnitY(w))\n"
        "  call DestroyTrigger(t)\n"
        "  if boarded then\n"
        "    call BJassAssert(not accepted, \"boarded Move accepted\")\n"
        "    call BJassAssert(moves == 0 and GetUnitCurrentOrder(w) == 852018, \"lost harvest\")\n"
        "  else\n"
        "    call BJassAssert(accepted, \"released Move refused\")\n"
        "    call BJassAssert(moves == 1 and GetUnitCurrentOrder(w) == 851986, \"released move\")\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\nendfunction\n"));
    FOR_LOOP(i, 2) {
        if (i) S_CargoReleaseUnit(wisp);
        jass_pushfunction(level.vm, jass_functionbyname(level.vm, "testMove"));
        jass_pushlighthandle(level.vm, wisp, "unit");
        jass_pushboolean(level.vm, !i);
        jass_call(level.vm, 2);
        if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
        T_ASSERT(!jass_rterror_pending(level.vm));
        jass_rterror_clear(level.vm);
        if (!i) T_EQ(S_CargoTransportForUnit(wisp), mine);
    }
    wmo_end(rows, old);
}
