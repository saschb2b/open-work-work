#ifdef BZ_TESTS
#include "t_utils.h"

static void run_timer_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        G_RunTimers();
        jass_runevents(level.vm);
        if (jass_rterror_pending(level.vm)) break;
    }
}

#define TIMER_ORDER_SCRIPT \
    "globals\n" \
    "  timer array slots\n" \
    "  string trace = \"\"\n" \
    "endglobals\n" \
    "function Record takes nothing returns nothing\n" \
    "  local integer i = 0\n" \
    "  loop\n" \
    "    exitwhen i == 5 or slots[i] == GetExpiredTimer()\n" \
    "    set i = i + 1\n" \
    "  endloop\n" \
    "  set trace = trace + I2S(i)\n" \
    "endfunction\n"

TEST(wc3_jass_timer_start_order, tied_timers_follow_reverse_start_order) {
    T_ASSERT(run_test_jass(TIMER_ORDER_SCRIPT
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i == 5\n"
        "    set slots[i] = CreateTimer()\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  loop\n"
        "    exitwhen i == 0\n"
        "    set i = i - 1\n"
        "    call TimerStart(slots[i], 0.5, false, function Record)\n"
        "  endloop\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"43210\", \"reverse starts: \" + trace)\n"
        "endfunction\n"));
    run_timer_frames(5);
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_timer_start_order, deadline_precedes_start_order_even_after_restart_and_slot_reuse) {
    T_ASSERT(run_test_jass(TIMER_ORDER_SCRIPT
        "function main takes nothing returns nothing\n"
        "  set slots[0] = CreateTimer()\n"
        "  set slots[1] = CreateTimer()\n"
        "  set slots[2] = CreateTimer()\n"
        "  set slots[3] = CreateTimer()\n"
        "  call DestroyTimer(slots[0])\n"
        "endfunction\n"
        "function Begin takes nothing returns nothing\n"
        "  call TimerStart(slots[2], 0.5, false, function Record)\n"
        "  call TimerStart(slots[1], 0.5, false, function Record)\n"
        "  call TimerStart(slots[2], 0.5, false, function Record)\n"
        "  set slots[0] = CreateTimer()\n"
        "  call TimerStart(slots[0], 0.5, false, function Record)\n"
        "  call TimerStart(slots[3], 0.45, false, function Record)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"3120\", \"earlier deadline, then first start, restart, and reused slot: \" + trace)\n"
        "endfunction\n"));
    uint32_t const count = level.num_timers;
    level.time += 10000;
    jass_callbyname(level.vm, "Begin", false);
    T_EQ(level.num_timers, count);
    run_timer_frames(5);
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_timer_start_order, negative_and_zero_timer_getters_follow_the_same_expiry) {
    bool const loaded = run_test_jass(TIMER_ORDER_SCRIPT
        "function NegativeExpired takes nothing returns nothing\n"
        "  call BJassAssert(TimerGetElapsed(GetExpiredTimer()) == -1.0, \"negative elapsed in the callback\")\n"
        "  call Record()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set slots[0] = CreateTimer()\n"
        "  set slots[1] = CreateTimer()\n"
        "  call TimerStart(slots[1], 0.0, false, function Record)\n"
        "  call TimerStart(slots[0], -1.0, false, function NegativeExpired)\n"
        "  call BJassAssert(TimerGetTimeout(slots[1]) == 0.0, \"zero timeout\")\n"
        "  call BJassAssert(TimerGetTimeout(slots[0]) == -1.0, \"negative timeout retains its sign\")\n"
        "  call BJassAssert(TimerGetElapsed(slots[0]) == 0.0 and TimerGetElapsed(slots[1]) == 0.0, \"neither elapsed yet\")\n"
        "  call BJassAssert(TimerGetRemaining(slots[0]) > 0.0 and TimerGetRemaining(slots[1]) > 0.0, \"both are pending\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"10\", \"zero and negative tie in start order\")\n"
        "  call BJassAssert(TimerGetElapsed(slots[0]) == -1.0, \"negative elapsed after expiry\")\n"
        "  call BJassAssert(TimerGetElapsed(slots[1]) == 0.0, \"zero elapsed after expiry\")\n"
        "  call BJassAssert(TimerGetRemaining(slots[0]) == 0.0 and TimerGetRemaining(slots[1]) == 0.0, \"both expired\")\n"
        "  call TimerStart(slots[0], 0.25, false, null)\n"
        "  call BJassAssert(TimerGetTimeout(slots[0]) == 0.25, \"positive restart clears the negative timeout\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;
    run_timer_frames(1);
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_timer_start_order, restored_timers_keep_their_order_before_a_fresh_start) {
    cstring_t path = Test_TempPath("wc3-jass-timer-start-order.sav");
    bool const loaded = run_test_jass(TIMER_ORDER_SCRIPT
        "function main takes nothing returns nothing\n"
        "  set slots[0] = CreateTimer()\n"
        "  set slots[1] = CreateTimer()\n"
        "  set slots[3] = CreateTimer()\n"
        "  call TimerStart(slots[1], 0.5, false, function Record)\n"
        "  call TimerStart(slots[0], 0.5, false, function Record)\n"
        "  call TimerStart(slots[3], -1.0, false, null)\n"
        "endfunction\n"
        "function StartFresh takes nothing returns nothing\n"
        "  set slots[2] = CreateTimer()\n"
        "  call TimerStart(slots[2], 0.3, false, function Record)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"102\", \"old ties retain order and precede the new start: \" + trace)\n"
        "  call BJassAssert(TimerGetTimeout(slots[3]) == -1.0 and TimerGetElapsed(slots[3]) == -1.0, \"negative timer survived reload\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;
    run_timer_frames(2);
    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        level.last_timer_start_order = 0; /* as on a fresh process loading this save */
        bool const restored = ReadGame(path);
        T_ASSERT(restored);
        if (restored) {
            jass_callbyname(level.vm, "StartFresh", false);
            run_timer_frames(3);
            if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
    }
    remove(path);
}
#endif
