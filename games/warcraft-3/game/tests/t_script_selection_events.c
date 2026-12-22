#ifdef BZ_TESTS
/* SelectUnit and ClearSelection raise the selection events in 1.29.2, as a click does. silent-events.j
 * (tools/parity/probes/) ran SelectUnit(u, true) twice, SelectUnit(u, false), SelectUnit(u, true) and
 * ClearSelection() in one script and got selected, selected, deselected, selected, deselected after it; the second
 * SelectUnit raised its event although the unit was selected already. Ours raised them for clicks alone (#3200). Only
 * a player with a machine selects: a slot nobody plays raises nothing. ShowUnit(u, false) takes u out of the selection
 * at once, and SelectUnit on the hidden u selects nothing and raises nothing (input-mirror-select.j, #3351).
 * See docs/games/warcraft-3/selection-and-control.md#jass-selection-events. */
#include "t_utils.h"

static void sse_setup(void) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) {
        g_edicts[i].client = &game.clients[i];
        game.clients[i].ps.number = (uint32_t)i;
        game.clients[i].connected = false;
    }
    game.clients[0].connected = true;
    currentplayer = NULL;
}

static cstring_t const sse_script =
    "globals\n"
    "  unit u = null\n"
    "  unit v = null\n"
    "  string seen = \"\"\n"
    "endglobals\n"
    "function sse_selected takes nothing returns nothing\n"
    "  set seen = seen + \"S\" + I2S(GetPlayerId(GetTriggerPlayer()))\n"
    "endfunction\n"
    "function sse_deselected takes nothing returns nothing\n"
    "  set seen = seen + \"D\" + I2S(GetPlayerId(GetTriggerPlayer()))\n"
    "endfunction\n"
    "function sse_watch takes player p returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SELECTED, null)\n"
    "  call TriggerAddAction(t, function sse_selected)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_DESELECTED, null)\n"
    "  call TriggerAddAction(t, function sse_deselected)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set v = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
    "  call sse_watch(Player(0))\n"
    "  call sse_watch(Player(1))\n"
    "endfunction\n"
    "function sse_probe takes nothing returns nothing\n"
    "  call SelectUnit(u, true)\n"
    "  call SelectUnit(u, true)\n"
    "  call SelectUnit(u, false)\n"
    "  call SelectUnit(u, true)\n"
    "  call ClearSelection()\n"
    "  call BJassAssert(seen == \"\", \"the events come after the script\")\n"
    "endfunction\n"
    "function sse_quiet takes nothing returns nothing\n"
    "  call SelectUnit(v, false)\n"
    "  call ClearSelection()\n"
    "endfunction\n"
    "function sse_local takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(1) then\n"
    "    call SelectUnit(v, true)\n"
    "  endif\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call SelectUnit(u, true)\n"
    "    call SelectUnit(v, true)\n"
    "    call ClearSelection()\n"
    "  endif\n"
    "endfunction\n"
    "function sse_both takes nothing returns nothing\n"
    "  call SelectUnit(u, true)\n"
    "  call SelectUnit(v, true)\n"
    "endfunction\n"
    "function sse_hide takes nothing returns nothing\n"
    "  call ShowUnit(u, false)\n"
    "  call BJassAssert(not IsUnitSelected(u, Player(0)), \"a unit leaves the selection as it is hidden\")\n"
    "  call BJassAssert(IsUnitSelected(v, Player(0)), \"the other one stays selected\")\n"
    "  call SelectUnit(u, true)\n"
    "  call BJassAssert(not IsUnitSelected(u, Player(0)), \"a hidden unit cannot be selected\")\n"
    "  call ShowUnit(u, true)\n"
    "  call BJassAssert(not IsUnitSelected(u, Player(0)), \"nor is it once it shows again\")\n"
    "endfunction\n"
    "function sse_check takes string expected returns nothing\n"
    "  call BJassAssert(seen == expected, \"seen \" + seen)\n"
    "endfunction\n"
    "function sse_check_probe takes nothing returns nothing\n"
    "  call sse_check(\"S0S0D0S0D0\")\n"
    "endfunction\n"
    "function sse_check_quiet takes nothing returns nothing\n"
    "  call sse_check(\"\")\n"
    "endfunction\n"
    "function sse_check_local takes nothing returns nothing\n"
    "  call sse_check(\"S0S0D0D0\")\n"
    "endfunction\n"
    "function sse_check_hide takes nothing returns nothing\n"
    "  call sse_check(\"S0S0\")\n"
    "endfunction\n";

static void sse_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

static void sse_run(cstring_t function, cstring_t check) {
    sse_call(function);
    G_RunEvents();
    jass_runevents(level.vm);
    sse_call(check);
    currentplayer = NULL;
}

TEST(wc3_script_selection_events, select_unit_and_clear_selection_raise_them_after_the_script) {
    sse_setup();
    T_ASSERT(run_test_jass(sse_script));
    sse_run("sse_probe", "sse_check_probe");
}

TEST(wc3_script_selection_events, nothing_selected_raises_nothing) {
    sse_setup();
    T_ASSERT(run_test_jass(sse_script));
    sse_run("sse_quiet", "sse_check_quiet");
}

TEST(wc3_script_selection_events, only_a_played_slot_selects_for_its_own_player) {
    sse_setup();
    T_ASSERT(run_test_jass(sse_script));
    sse_run("sse_local", "sse_check_local");
}

TEST(wc3_script_selection_events, a_hidden_unit_is_out_of_the_selection_at_once) {
    sse_setup();
    T_ASSERT(run_test_jass(sse_script));
    sse_call("sse_both");
    game.clients[0].selection_dirty = false;
    sse_run("sse_hide", "sse_check_hide");
    T_ASSERT(game.clients[0].selection_dirty); /* its machine hears of it */
}
#endif
