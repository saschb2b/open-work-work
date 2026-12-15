#ifdef BZ_TESTS
#include "t_utils.h"

/* #1791: read the actual damage times from the victim triggers, including a mid-frame EFFECT. */
static void cdc_run(uint32_t offset) {
    static char const data[] =
        "ID;PWXL;N;EBB;Y2;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"Rng1\"\n"
        "C;Y2;X1;K\"AOcl\"\nC;Y2;X2;K\"AOcl\"\nC;Y2;X3;K\"ground,enemy\"\n"
        "C;Y2;X4;K85\nC;Y2;X5;K3\nC;Y2;X6;K0.15\nC;Y2;X7;K500\nC;Y2;X8;K700\nE\n";
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer clock = null\n"
        "  integer hits = 0\n"
        "  integer array at\n"
        "endglobals\n"
        "function hit takes nothing returns nothing\n"
        "  set hits = hits + 1\n"
        "  set at[hits] = R2I(TimerGetElapsed(clock) * 1000.0 + 0.5)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local integer i = 0\n"
        "  local unit u\n"
        "  loop\n"
        "    exitwhen i == 3\n"
        "    set u = CreateUnit(Player(1), 'hfoo', 150.0 + 120.0 * i, 0.0, 0.0)\n"
        "    call PauseUnit(u, true)\n"
        "    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call TriggerAddAction(t, function hit)\n"
        "  set clock = CreateTimer()\n"
        "  call TimerStart(clock, 5.0, false, null)\n"
        "endfunction\n"
        "function boundary takes nothing returns nothing\n"
        "  call BJassAssert(at[1] == 250, \"first strike\")\n"
        "endfunction\n"
        "function midframe takes nothing returns nothing\n"
        "  call BJassAssert(at[1] == 220, \"first strike after earlier effect\")\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(hits == 3, \"three strikes\")\n"
        "  call BJassAssert(at[2] - at[1] == 250 and at[3] - at[2] == 250, \"bounce intervals\")\n"
        "endfunction\n"));
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t const code = FS_SLKKey("AOcl");
    edict_t *caster = alloc_test_unit(FS_SLKKey("Ofar"), 0, 0), *first = NULL;
    caster->s.player = 0;
    caster->svflags |= SVF_MONSTER;
    caster->health.value = caster->health.max_value = 500;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    memset(level.alliances, 0, sizeof(level.alliances));
    FILTER_EDICTS(u, u->inuse && u->class_id == FS_SLKKey("hfoo")) {
        u->targtype = TARG_GROUND;
        u->health.value = u->health.max_value = 500;
        if (!first) first = u;
    }
    T_NOT_NULL(first);
    level.timer_at = level.time - offset;
    T_ASSERT(S_CastUnitTargetSpell(caster, code, first));
    level.timer_at = 0;
    FOR_LOOP(i, 8) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        if (i == 2) T_FEQ(first->health.value, 415, 0.001f);
        G_RunEntities();
    }
    jass_callbyname(level.vm, offset ? "midframe" : "boundary", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_chain_clock, strikes_at_each_quarter_second) { cdc_run(0); }
TEST(wc3_chain_clock, strikes_follow_a_midframe_effect) { cdc_run(30); }
#endif
