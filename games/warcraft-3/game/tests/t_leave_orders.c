#ifdef BZ_TESTS
/* #3199: 1.29.2 issues Defend's "undefend" and Immolation's "unimmolation" as their unit dies, is removed, decays,
 * changes owner, is paused or unpaused or loses the ability, and SetUnitOwner and PauseUnit raise a stop and a point
 * order 851973 for every unit (tools/parity/probes/undefend-events.j, owner-pause-events.j). Ours raised them only for
 * a unit a transport took in. Each order event appends its letter (U undefend, I unimmolation, S stop, P 851973), the
 * unit's Defend and Immolation level, its owner, "x" when it reads dead and "!" when its user data no longer answers.
 * W is the unit's death as a widget and D the one its player hears: the orders fall between them (remove-order.j).
 * See docs/games/warcraft-3/issued-target-order-events.md#off-orders-as-a-unit-goes. */
#include "t_utils.h"

void free_slk_rows(slkTestData_t *rows);

typedef struct {
    slkTestData_t *rows, *old;
} loFix_t;

static void lo_setup(loFix_t *fix) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) {
        g_edicts[i].client = &game.clients[i];
        game.clients[i].ps.number = (uint32_t)i;
    }
    currentplayer = NULL;
    fix->rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X3;Y3;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\n"
        "C;X1;Y2;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nC;X1;Y3;K\"AEim\"\nC;X2;K\"AEim\"\nC;X3;K1\nE\n");
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"
                                     "[AEim]\nOrder=immolation\nUnorder=unimmolation\n"));
    level.started = level.scriptsStarted = true;
}

static void lo_done(loFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities();
}

static cstring_t const lo_script =
    "globals\n"
    "  unit u = null\n"
    "  string seen = \"\"\n"
    "endglobals\n"
    "function lo_order takes nothing returns nothing\n"
    "  local integer id = GetIssuedOrderId()\n"
    "  local unit t = GetTriggerUnit()\n"
    "  local string s = I2S(id)\n"
    "  if id == 852056 then\n"
    "    set s = \"U\"\n"
    "  elseif id == 852178 then\n"
    "    set s = \"I\"\n"
    "  elseif id == 851972 then\n"
    "    set s = \"S\"\n"
    "  elseif id == 851973 then\n"
    "    set s = \"P\"\n"
    "  endif\n"
    "  set s = s + I2S(GetUnitAbilityLevel(t, 'Adef') + GetUnitAbilityLevel(t, 'AEim')) + I2S(GetPlayerId(GetOwningPlayer(t)))\n"
    "  if IsUnitType(t, UNIT_TYPE_DEAD) then\n"
    "    set s = s + \"x\"\n"
    "  endif\n"
    "  if GetUnitUserData(t) != 7 then\n"
    "    set s = s + \"!\"\n"
    "  endif\n"
    "  set seen = seen + s + \" \"\n"
    "endfunction\n"
    "function lo_death takes nothing returns nothing\n"
    "  set seen = seen + \"D \"\n"
    "endfunction\n"
    "function lo_watch takes player p returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(t, function lo_order)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_DEATH, null)\n"
    "  call TriggerAddAction(t, function lo_death)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call lo_watch(Player(0))\n"
    "  call lo_watch(Player(1))\n"
    "endfunction\n"
    "function lo_widget takes nothing returns nothing\n"
    "  set seen = seen + \"W \"\n"
    "endfunction\n"
    "function lo_make takes integer id returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set u = CreateUnit(Player(0), id, 0.0, 0.0, 0.0)\n"
    "  call SetUnitUserData(u, 7)\n"
    "  call TriggerRegisterDeathEvent(t, u)\n"
    "  call TriggerAddAction(t, function lo_widget)\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function lo_check takes string expected returns nothing\n"
    "  call BJassAssert(seen == expected, \"seen \" + seen)\n"
    "endfunction\n"
    "function lo_kill takes nothing returns nothing\n"
    "  call lo_make('hfoo')\n"
    "  call KillUnit(u)\n"
    "  call lo_check(\"W U10x D \")\n"
    "endfunction\n"
    "function lo_remove takes nothing returns nothing\n"
    "  call RemoveUnit(u)\n"
    "  call lo_check(\"W U10x D \")\n"
    "endfunction\n"
    "function lo_remove_living takes nothing returns nothing\n"
    "  call lo_make('hfoo')\n"
    "  call RemoveUnit(u)\n"
    "  call lo_check(\"\")\n"
    "endfunction\n"
    "function lo_own_order takes nothing returns nothing\n"
    "  set seen = seen + \"u\" + I2S(GetUnitAbilityLevel(GetTriggerUnit(), 'Adef')) + \" \"\n"
    "endfunction\n"
    "function lo_remove_heard takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call lo_make('hfoo')\n"
    "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_ORDER)\n"
    "  call TriggerAddAction(t, function lo_own_order)\n"
    "  call RemoveUnit(u)\n"
    "  call lo_check(\"\")\n"
    "endfunction\n"
    "function lo_after_heard takes nothing returns nothing\n"
    "  call lo_check(\"W U10x u1 U00x u0 \")\n"
    "endfunction\n"
    "function lo_owner takes nothing returns nothing\n"
    "  call lo_make('hfoo')\n"
    "  call SetUnitOwner(u, Player(0), true)\n"
    "  call lo_check(\"\")\n"
    "  call SetUnitOwner(u, Player(1), true)\n"
    "  call lo_check(\"S10 U11 \")\n"
    "endfunction\n"
    "function lo_pause takes nothing returns nothing\n"
    "  call lo_make('hfoo')\n"
    "  call PauseUnit(u, true)\n"
    "  call lo_check(\"P10 U10 \")\n"
    "  call PauseUnit(u, true)\n"
    "  call lo_check(\"P10 U10 \")\n"
    "  call PauseUnit(u, false)\n"
    "  call lo_check(\"P10 U10 \")\n"
    "endfunction\n"
    "function lo_ability takes nothing returns nothing\n"
    "  call lo_make('hfoo')\n"
    "  call ShowUnit(u, false)\n"
    "  call ShowUnit(u, true)\n"
    "  call BJassAssert(UnitRemoveAbility(u, 'Adef'), \"removed\")\n"
    "  call lo_check(\"U00 U00 \")\n"
    "  call BJassAssert(UnitAddAbility(u, 'Adef'), \"added\")\n"
    "  call lo_check(\"U00 U00 \")\n"
    "endfunction\n"
    "function lo_order_off takes nothing returns nothing\n"
    "  call lo_make('hfoo')\n"
    "  call BJassAssert(not IssueImmediateOrder(u, \"undefend\"), \"undefend while off\")\n"
    "  call lo_check(\"\")\n"
    "endfunction\n"
    "function lo_immolation takes nothing returns nothing\n"
    "  call lo_make('hpea')\n"
    "  call BJassAssert(UnitAddAbility(u, 'AEim'), \"added\")\n"
    "  call KillUnit(u)\n"
    "  call lo_check(\"W I10x D \")\n"
    "endfunction\n"
    "function lo_plain takes nothing returns nothing\n"
    "  call lo_make('hpea')\n"
    "  call KillUnit(u)\n"
    "  call RemoveUnit(u)\n"
    "  call lo_check(\"W D \")\n"
    "endfunction\n"
    "function lo_defend_on takes nothing returns nothing\n"
    "  call lo_make('hfoo')\n"
    "  call BJassAssert(IssueImmediateOrder(u, \"defend\"), \"defend\")\n"
    "endfunction\n"
    "function lo_seen_clear takes nothing returns nothing\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function lo_ability_on takes nothing returns nothing\n"
    "  call BJassAssert(UnitRemoveAbility(u, 'Adef'), \"removed\")\n"
    "  call lo_check(\"U00 U00 \")\n"
    "endfunction\n"
    "function lo_remove_on takes nothing returns nothing\n"
    "  call RemoveUnit(u)\n"
    "  call lo_check(\"\")\n"
    "endfunction\n"
    "function lo_kill_on takes nothing returns nothing\n"
    "  call KillUnit(u)\n"
    "  call RemoveUnit(u)\n"
    "  call lo_check(\"W U10x D \")\n"
    "endfunction\n"
    "function lo_after_kill takes nothing returns nothing\n"
    "  call lo_check(\"W U10x D W U00x \")\n"
    "endfunction\n"
    "function lo_after_decay takes nothing returns nothing\n"
    "  call lo_check(\"W U10x D U00x \")\n"
    "endfunction\n"
    "function lo_after_living takes nothing returns nothing\n"
    "  call lo_check(\"W U10x U00x \")\n"
    "endfunction\n"
    "function lo_after_owner takes nothing returns nothing\n"
    "  call lo_check(\"S10 U11 \")\n"
    "endfunction\n"
    "function lo_after_pause takes nothing returns nothing\n"
    "  call lo_check(\"P10 U10 U10 \")\n"
    "endfunction\n"
    "function lo_after_ability takes nothing returns nothing\n"
    "  call lo_check(\"U00 U00 \")\n"
    "endfunction\n"
    "function lo_after_nothing takes nothing returns nothing\n"
    "  call lo_check(\"\")\n"
    "endfunction\n"
    "function lo_after_death takes nothing returns nothing\n"
    "  call lo_check(\"W D W \")\n"
    "endfunction\n";

static void lo_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

/* The next frame: its event pass and RemoveUnit's queue. */
static void lo_frame(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* One script case: `act` checks what ran inside its calls, `after` what the next frame added. */
static void lo_case(cstring_t act, cstring_t act2, cstring_t after) {
    loFix_t fix;
    lo_setup(&fix);
    T_ASSERT(run_test_jass(lo_script));
    lo_call(act);
    if (act2) lo_call(act2);
    lo_frame();
    lo_call(after);
    lo_done(&fix);
}

TEST(wc3_leave_orders, killunit_issues_undefend_before_the_death_and_removeunit_again_at_level_0) {
    lo_case("lo_kill", "lo_remove", "lo_after_kill");
}

TEST(wc3_leave_orders, removing_a_living_unit_issues_it_twice_after_the_script) {
    lo_case("lo_remove_living", NULL, "lo_after_living");
}

/* remove-own-events.j: a trigger on the unit itself hears both, after its player's. Ours dropped them for it. */
TEST(wc3_leave_orders, the_removed_units_own_trigger_hears_both) {
    lo_case("lo_remove_heard", NULL, "lo_after_heard");
}

TEST(wc3_leave_orders, an_owner_change_stops_for_the_old_owner_then_issues_it_for_the_new) {
    lo_case("lo_owner", NULL, "lo_after_owner");
}

TEST(wc3_leave_orders, a_pause_raises_851973_and_it_in_the_call_the_unpause_after_the_script) {
    lo_case("lo_pause", NULL, "lo_after_pause");
}

TEST(wc3_leave_orders, removing_the_ability_issues_it_twice_at_level_0) {
    lo_case("lo_ability", NULL, "lo_after_ability");
}

TEST(wc3_leave_orders, a_script_undefend_while_defend_is_off_is_refused) {
    lo_case("lo_order_off", NULL, "lo_after_nothing");
}

TEST(wc3_leave_orders, immolation_issues_unimmolation_and_a_unit_without_either_nothing) {
    lo_case("lo_immolation", "lo_plain", "lo_after_death");
}

/* The Footman the script made, NULL when there is none. */
static edict_t *lo_footman(void) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('h','f','o','o')) return g_edicts + i;
    return NULL;
}

/* A case run with the Footman's Defend switched on first. 1.29.2 read Defend's level 0 in the second "undefend" of a
 * unit whose Defend was on (case D of undefend-events.j); ours read 1, the "on" status outliving its ability, and a
 * Footman that lost Defend kept its damage reduction. */
static void lo_case_on(cstring_t act, cstring_t after) {
    loFix_t fix;
    uint32_t const adef = MAKEFOURCC('A','d','e','f');
    uint32_t frames = 0;
    lo_setup(&fix);
    T_ASSERT(run_test_jass(lo_script));
    lo_call("lo_defend_on");
    edict_t *foot = lo_footman();
    T_NOT_NULL(foot);
    while (foot && frames++ < 20 && !G_UnitStatusLevel(foot, adef)) lo_frame();
    T_ASSERT(foot && G_UnitStatusLevel(foot, adef));
    lo_call("lo_seen_clear");
    lo_call(act);
    lo_frame();
    T_ASSERT(!foot || !foot->inuse || !G_UnitStatusLevel(foot, adef));
    lo_call(after);
    lo_done(&fix);
}

TEST(wc3_leave_orders, removing_defend_while_it_is_on_ends_it_and_reads_level_0) {
    lo_case_on("lo_ability_on", "lo_after_ability");
}

TEST(wc3_leave_orders, removing_a_living_unit_with_defend_on_reads_level_0_the_second_time) {
    lo_case_on("lo_remove_on", "lo_after_living");
}

TEST(wc3_leave_orders, removing_a_corpse_whose_defend_was_on_reads_level_0) {
    lo_case_on("lo_kill_on", "lo_after_kill");
}

/* The corpse's decay frees it inside the entity pass: its event runs before the free, not lost with the edict. */
TEST(wc3_leave_orders, a_decayed_corpse_issues_it_at_level_0_while_its_data_answers) {
    loFix_t fix;
    uint32_t frames = 0, serial = 0;
    float const decay = game.constants.decayTime, bones = game.constants.boneDecayTime;
    lo_setup(&fix);
    T_ASSERT(run_test_jass(lo_script));
    lo_call("lo_kill");
    edict_t *foot = lo_footman();
    T_NOT_NULL(foot);
    if (foot) serial = foot->serial;
    /* The fixture's Footman has no model, so its Death clip never ends: start the decay as that end does. */
    game.constants.decayTime = game.constants.boneDecayTime = 0.5f;
    if (foot) unit_begin_decay(foot);
    while (foot && frames++ < 100 && foot->inuse && foot->serial == serial) lo_frame();
    T_ASSERT(foot && (!foot->inuse || foot->serial != serial));
    lo_call("lo_after_decay"); /* its widget dies once (widget-death-end.j) */
    game.constants.decayTime = decay, game.constants.boneDecayTime = bones;
    lo_done(&fix);
}
#endif
