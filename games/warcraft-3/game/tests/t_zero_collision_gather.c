#ifdef BZ_TESTS
/* #969. 35 individual orders in the centred probe, with the Shade's turnRate and propWin.
 * The retail wave still has 16 moving 13 s after spawn (14 from the south).
 * By 25 s all face inwards, 25 or 26 within 100 of the click. On the way a fifth of the steps are short ones. */
#include "test.h"
#include "t_utils.h"
#include "t_move_overtake_yield.h"
#include "../g_local.h"

TEST(wc3_zero_collision_gather, walkers_fill_both_sides_then_face_the_click) {
    edict_t *units[35];
    vec2_t const goal = { 0, 0 };
    vec2_t previous[35];
    if (!zcc_wave(units, MAKE(vec2_t, -2560, 0), goal, true)) return;
    int part = 0, steps = 0;
    FOR_LOOP(tick, 125) {
        FOR_LOOP(i, 35) previous[i] = units[i]->s.origin2;
        oy_frame();
        FOR_LOOP(i, 35) {
            float const step = Vector2_distance(&units[i]->s.origin2, &previous[i]);
            if (tick < 70 && units[i]->movement && step > 0.5f) steps++, part += step < 33;
        }
    }
    FOR_LOOP(i, 35) previous[i] = units[i]->s.origin2;
    FOR_LOOP(tick, 5) oy_frame();
    int moving = 0, inside = 0, facing = 0;
    FOR_LOOP(i, 35)
        if (Vector2_distance(&units[i]->s.origin2, &previous[i]) > 1) moving++;
    FOR_LOOP(tick, 120) oy_frame();
    vec2_t min = goal, max = goal;
    FOR_LOOP(i, 35) {
        vec2_t const p = units[i]->s.origin2;
        vec2_t const delta = Vector2_sub(&goal, &p);
        float const distance = Vector2_len(&delta);
        min.x = MIN(min.x, p.x);
        min.y = MIN(min.y, p.y);
        max.x = MAX(max.x, p.x);
        max.y = MAX(max.y, p.y);
        if (distance <= 100) inside++;
        if (distance < 1 || cosf(units[i]->s.angle - atan2f(delta.y, delta.x)) > 0.9f) facing++;
        T_NULL(units[i]->movement);
    }
    fprintf(stderr, "wc3_zero_collision_gather: short steps %d of %d, moving %d, within 100 %d, facing %d, span %.1f x %.1f\n",
            part, steps, moving, inside, facing, max.x - min.x, max.y - min.y);
    /* 1.29.2's walkers closed up on the one ahead with a short step on a fifth of their walking ticks; none did here. */
    T_ASSERT(part * 10 >= steps);
    /* Allow one path cell either way on the measured spans. */
    T_ASSERT(moving >= 8 && moving <= 22);
    T_ASSERT(inside >= 22 && inside <= 28);
    T_ASSERT(facing >= 33);
    T_FEQ(max.x - min.x, 202, 32);
    T_FEQ(max.y - min.y, 239, 32);
}
#endif
