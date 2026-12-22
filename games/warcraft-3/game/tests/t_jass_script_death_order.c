#ifdef BZ_TESTS
#include "t_utils.h"

static void jass_script_death_order(cstring_t killer) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit victim = null\n"
        "  string calls = \"\"\n"
        "endglobals\n"
        "function check_state takes nothing returns nothing\n"
        "  call BJassAssert(IsUnitType(victim, UNIT_TYPE_DEAD), \"death is authoritative\")\n"
        "  call BJassAssert(GetWidgetLife(victim) == 0.0, \"death reads zero life\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(victim) == 0, \"death retires the move order\")\n"
        "  call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED) == 0, \"death clears food\")\n"
        "endfunction\n"
        "function on_unit takes nothing returns nothing\n"
        "  call BJassAssert(GetTriggerUnit() == victim, \"unit callback context\")\n"
        "  call check_state()\n"
        "  set calls = calls + \"U\"\n"
        "endfunction\n"
        "function on_player takes nothing returns nothing\n"
        "  call BJassAssert(GetTriggerUnit() == victim, \"player-unit callback context\")\n"
        "  call check_state()\n"
        "  set calls = calls + \"P\"\n"
        "endfunction\n"
        "function verify_calls takes nothing returns nothing\n"
        "  call BJassAssert(calls == \"PU\", \"one player-unit then one unit callback before returning: \" + calls)\n"
        "  call check_state()\n"
        "endfunction\n"
        "function kill_direct takes nothing returns nothing\n"
        "  call KillUnit(victim)\n"
        "  call verify_calls()\n"
        "  call KillUnit(victim)\n"
        "  call verify_calls()\n"
        "endfunction\n"
        "function kill_by_widget takes nothing returns nothing\n"
        "  call SetWidgetLife(victim, 0.5)\n"
        "  call BJassAssert(calls == \"\" and not IsUnitType(victim, UNIT_TYPE_DEAD), \"positive widget life stays alive\")\n"
        "  call SetWidgetLife(victim, 0.0)\n"
        "  call verify_calls()\n"
        "  call SetWidgetLife(victim, 0.0)\n"
        "  call verify_calls()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger u = CreateTrigger()\n"
        "  local trigger p = CreateTrigger()\n"
        "  set victim = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(u, victim, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(u, function on_unit)\n"
        "  call TriggerRegisterPlayerUnitEvent(p, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddAction(p, function on_player)\n"
        "  call BJassAssert(IssuePointOrder(victim, \"move\", 200.0, 0.0), \"unit starts with a move\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(victim) != 0, \"move is still active\")\n"
        "  call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED) > 0, \"unit used food\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    jass_callbyname(level.vm, killer, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", killer, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (jass_rterror_pending(level.vm)) return;
    G_RunEvents();
    jass_callbyname(level.vm, "verify_calls", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_script_death_order, kill_unit_orders_callbacks_inside_the_call) {
    jass_script_death_order("kill_direct");
}

TEST(wc3_jass_script_death_order, set_widget_life_orders_callbacks_inside_the_call) {
    jass_script_death_order("kill_by_widget");
}

/* It waited for the frame's pass here; 1.29.2 ran it before the native returned (widget-death-event.j). */
TEST(wc3_jass_script_death_order, set_widget_life_runs_a_destructables_trigger_inside_the_call) {
    static cstring_t const slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\n"
        "C;Y2;X1;K\"B004\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\n"
        "E\n";
    slkTestData_t *rows = parse_slk_string(slk);
    setup_test_world();
    slkTestData_t *saved = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer deaths = 0\n"
        "endglobals\n"
        "function on_death takes nothing returns nothing\n"
        "  set deaths = deaths + 1\n"
        "endfunction\n"
        "function verify_death takes nothing returns nothing\n"
        "  call BJassAssert(deaths == 1, \"and not again on the event pass\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local destructable d = CreateDestructable('B004', 0.0, 0.0, 0.0, 1.0, 0)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call BJassAssert(d != null and GetWidgetLife(d) > 0.0, \"live destructable\")\n"
        "  call TriggerRegisterDeathEvent(t, d)\n"
        "  call TriggerAddAction(t, function on_death)\n"
        "  call SetWidgetLife(d, 0.0)\n"
        "  call BJassAssert(GetWidgetLife(d) == 0.0 and deaths == 1, \"its trigger has run inside the call\")\n"
        "endfunction\n"));
    if (!jass_rterror_pending(level.vm)) {
        G_RunEvents();
        jass_callbyname(level.vm, "verify_death", true);
        jass_runevents(level.vm);
        T_ASSERT(!jass_rterror_pending(level.vm));
    }
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
}
#endif
