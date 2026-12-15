#include "../skills/s_hit_clock.h"

/* At 1 s the next movement update is 1.02. Mirrored turns of 45 degrees
 * take one update before Board can admit the Peon on the next one. */
static void bbt_turn(float degrees, uint32_t at, bool cancel) {
    bboWorld_t w;
    bbo_begin(&w, 160);
    level.time = level.timer_at = 1000;
    w.peon->unitinfo.TurnSpeed = 0.6f;
    w.peon->facing = DEG2RAD(180 + degrees);
    T_ASSERT(unit_issueimmediateorder(w.burrow, "battlestations"));
    level.timer_at = 0;
    T_NULL(S_CargoTransportForUnit(w.peon));
    T_EQ(G_ScriptCurrentOrderId(w.peon), G_OrderId("board"));
    G_RunEntities();
    while (level.time + FRAMETIME < at) {
        level.time += FRAMETIME;
        G_RunTimers();
        G_RunEntities();
        T_NULL(S_CargoTransportForUnit(w.peon));
    }
    level.time += FRAMETIME;
    S_CollectFrameHits();
    uint64_t left = 0;
    T_ASSERT(S_NextFrameHit(&left));
    T_EQ(left, (level.time - at) * TIMER_TICKS_PER_MS);
    if (cancel) order_stop(w.peon);
    if (S_NextFrameHit(&left)) S_RunFrameHit();
    T_EQ(S_CargoTransportForUnit(w.peon), cancel ? NULL : w.burrow);
    T_FEQ(w.peon->s.origin2.x, 160, 0.001f);
    T_FEQ(w.peon->s.origin2.y, 0, 0.001f);
    bbo_end(&w);
}

TEST(wc3_burrow_turn, aligned) { bbt_turn(0, 1020, false); }
TEST(wc3_burrow_turn, left) { bbt_turn(45, 1050, false); }
TEST(wc3_burrow_turn, right) { bbt_turn(-45, 1050, false); }
TEST(wc3_burrow_turn, about_face) { bbt_turn(180, 1170, false); }
TEST(wc3_burrow_turn, stop_cancels_admission) { bbt_turn(15, 1050, true); }

/* Lost Temple Stand Down's second exit. The interrupted point order spends
 * 11.97 turning east. Board turns back at 12.00 and 12.03, then loads at 12.06. */
static void bbt_recall(bool move) {
    bboWorld_t w;
    bbo_begin(&w, -16);
    w.peon->s.origin2.y = -112;
    w.peon->unitinfo.TurnSpeed = 0.6f;
    w.peon->facing = DEG2RAD(67.471f);
    gi.LinkEntity(w.peon);
    level.time = 12000;
    level.timer_at = 11950;
    vec2_t const goal = { 1200, 0 };
    if (move) T_ASSERT(unit_issueorder(w.peon, "move", &goal));
    level.timer_at = 12000;
    T_ASSERT(unit_issueimmediateorder(w.burrow, "battlestations"));
    level.timer_at = 0;
    G_RunEntities();
    T_NULL(S_CargoTransportForUnit(w.peon));
    level.time += FRAMETIME;
    S_CollectFrameHits();
    uint64_t left = 0;
    T_ASSERT(S_NextFrameHit(&left));
    T_EQ(left, (move ? 40 : 70) * TIMER_TICKS_PER_MS);
    if (S_NextFrameHit(&left)) S_RunFrameHit();
    T_EQ(S_CargoTransportForUnit(w.peon), w.burrow);
    T_FEQ(w.peon->s.origin2.x, -16, 0.001f);
    T_FEQ(w.peon->s.origin2.y, -112, 0.001f);
    bbo_end(&w);
}

TEST(wc3_burrow_turn, interrupted_move) { bbt_recall(true); }
TEST(wc3_burrow_turn, idle_recall) { bbt_recall(false); }

/* A timer can issue Board after the pass collected deadlines. Later timers
 * in this same frame must still see the admission on the 1.02 update. */
TEST(wc3_burrow_turn, order_inside_timer_pass) {
    bboWorld_t w;
    bbo_begin(&w, 160);
    w.peon->facing = M_PI;
    level.time = 1100;
    S_CollectFrameHits();
    level.timer_at = 1010;
    T_ASSERT(unit_issueimmediateorder(w.burrow, "battlestations"));
    level.timer_at = 0;
    uint64_t left = 0;
    T_ASSERT(S_NextFrameHit(&left));
    T_EQ(left, 80 * TIMER_TICKS_PER_MS);
    if (S_NextFrameHit(&left)) S_RunFrameHit();
    T_EQ(S_CargoTransportForUnit(w.peon), w.burrow);
    bbo_end(&w);
}
