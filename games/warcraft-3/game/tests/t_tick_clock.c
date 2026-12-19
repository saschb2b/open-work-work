#ifdef BZ_TESTS
#include "t_utils.h"
#include "core/g_tick_clock.h"

/* #2342. Trainings of 1.29.2 begun on a whole second: `late` microseconds after the second they were due, measured
 * with a clock that resolves 0.03 ms (docs/games/warcraft-3/tick-clock.md). */
typedef struct {
    uint32_t start, seconds;
    int32_t late;
} tickFinish_t;

static tickFinish_t const tc_finish[] = {
    { 0, 15, 3510 }, { 0, 20, 2660 }, { 0, 26, 1650 }, { 0, 30, 980 }, { 16, 15, 820 }, { 0, 40, 1240 },
    { 22, 20, 140 }, { 32, 15, -2610 }, { 28, 26, -1450 }, { 44, 20, 3040 }, { 42, 40, -1850 }, { 88, 20, 3860 },
    { 96, 15, -2790 }, { 110, 20, -1300 }, { 136, 26, -2840 }, { 162, 26, -1920 }, { 192, 15, 3580 }, { 214, 26, -40 },
    { 240, 15, 3750 }, { 238, 20, 1390 },
};

TEST(wc3_tick_clock, trainings_end_on_the_measured_step) {
    FOR_LOOP(i, sizeof(tc_finish) / sizeof(*tc_finish)) {
        tickFinish_t const *it = tc_finish + i;
        double const due = it->start + it->seconds, from = G_TickClock(it->start).at + it->seconds;
        tickClock_t const end = G_TickClock(from);
        double const finish = end.at >= from ? end.at : end.next;
        T_FEQ((float)((finish - due) * 1e6), (float)it->late, 40.0f);
        T_EQ(G_TicksDone(it->start * 1000, it->seconds, (uint32_t)due * 1000), it->late <= 0);
        T_ASSERT(G_TicksDone(it->start * 1000, it->seconds, (uint32_t)due * 1000 + 100));
        T_ASSERT(!G_TicksDone(it->start * 1000, it->seconds, (uint32_t)due * 1000 - 100));
    }
}

/* Past 300 s the clock starts over. These finishes came before (true) or after the pass they were due on. */
TEST(wc3_tick_clock, the_clock_starts_over_after_five_minutes) {
    static struct { uint32_t start, seconds; bool before; } const run[] = {
        { 260, 20, true }, { 250, 30, false }, { 280, 20, true }, { 302, 20, false }, { 312, 30, false },
        { 322, 26, false }, { 352, 15, false }, { 368, 15, true }, { 388, 20, false }, { 468, 30, false },
        { 580, 20, true }, { 594, 30, true }, { 600, 20, false }, { 614, 26, false }, { 748, 30, true }, { 784, 15, false },
    };
    FOR_LOOP(i, sizeof(run) / sizeof(*run))
        T_EQ(G_TicksDone(run[i].start * 1000, run[i].seconds, (run[i].start + run[i].seconds) * 1000), run[i].before);
}

/* Each step is the next one's predecessor, also where the float grows a digit and where the clock starts over. */
TEST(wc3_tick_clock, steps_follow_each_other) {
    static double const around[] = { 0, 0.005, 1, 2, 16, 64, 128, 256, 299.99, 300, 599.99, 3600 };
    FOR_LOOP(i, sizeof(around) / sizeof(*around)) {
        tickClock_t step = G_TickClock(around[i]);
        T_ASSERT(step.at <= around[i] && step.next > around[i]);
        FOR_LOOP(j, 10) {
            tickClock_t const then = G_TickClock(step.next);
            T_ASSERT(then.at == step.next);
            T_ASSERT(then.next - then.at > 0.0049 && then.next - then.at < 0.0051);
            step = then;
        }
    }
}
#endif
