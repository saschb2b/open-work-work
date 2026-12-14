/*
 * t_kill_unit_events_now.c -- KillUnit and a lethal UnitDamageTarget run the unit's death triggers before they return,
 * as 1.29.2 does: a trigger disabled around the kill never runs, and the line after the kill sees what the death
 * trigger did. Measured with a probe map in 1.29.2 (this script's order: "1 2 3 | B 4 | C 5 | E 6"); ours queued the
 * deaths for the frame's event pass ("1 2 3 | 4 | 5 | 6 A B E"), so Battleships Crossfire, which kills the Goblin
 * castle with its victory trigger disabled when nobody plays the Goblins, declared the South Alliance the winner at
 * the start.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_kill_unit_events_now, death_triggers_run_inside_the_killing_native) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string kd_log = \"\"\n"
        "endglobals\n"
        "function KD_A takes nothing returns nothing\n"
        "  set kd_log = kd_log + \" A\"\n"
        "endfunction\n"
        "function KD_B takes nothing returns nothing\n"
        "  set kd_log = kd_log + \" B\"\n"
        "endfunction\n"
        "function KD_C takes nothing returns nothing\n"
        "  set kd_log = kd_log + \" C\"\n"
        "endfunction\n"
        "function KD_E takes nothing returns nothing\n"
        "  set kd_log = kd_log + \" E\"\n"
        "endfunction\n"
        "function KD_Verify takes nothing returns nothing\n"
        "  call BJassAssert(kd_log == \"1 2 3 | B 4 | C 5 | E 6\", \"a queued death trigger ran later: \" + kd_log)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit u1 = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit u2 = CreateUnit(Player(1), 'hfoo', 128.0, 0.0, 0.0)\n"
        "  local unit u3 = CreateUnit(Player(1), 'hfoo', 256.0, 0.0, 0.0)\n"
        "  local unit u4 = CreateUnit(Player(1), 'hfoo', 384.0, 0.0, 0.0)\n"
        "  local unit k = CreateUnit(Player(0), 'hfoo', 384.0, -128.0, 0.0)\n"
        "  local trigger ta = CreateTrigger()\n"
        "  local trigger tb = CreateTrigger()\n"
        "  local trigger tc = CreateTrigger()\n"
        "  local trigger te = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(ta, u1, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(ta, function KD_A)\n"
        "  call TriggerRegisterUnitEvent(tb, u2, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(tb, function KD_B)\n"
        "  call TriggerRegisterPlayerUnitEvent(tc, Player(1), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddAction(tc, function KD_C)\n"
        "  call DisableTrigger(tc)\n"
        "  call TriggerRegisterUnitEvent(te, u4, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(te, function KD_E)\n"
        "  set kd_log = \"1\"\n"
        "  call DisableTrigger(ta)\n"
        "  call KillUnit(u1)\n"
        "  set kd_log = kd_log + \" 2\"\n"
        "  call EnableTrigger(ta)\n"
        "  set kd_log = kd_log + \" 3 |\"\n"
        "  call KillUnit(u2)\n"
        "  set kd_log = kd_log + \" 4 |\"\n"
        "  call EnableTrigger(tc)\n"
        "  call KillUnit(u3)\n"
        "  set kd_log = kd_log + \" 5 |\"\n"
        "  call DisableTrigger(tc)\n"
        "  call UnitDamageTarget(k, u4, 100000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)\n"
        "  set kd_log = kd_log + \" 6\"\n"
        "  call KD_Verify()\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "KD_Verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
