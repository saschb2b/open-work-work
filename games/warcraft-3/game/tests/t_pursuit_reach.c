#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* Replay the runner's positions independently of steering. A Footman closes 27 per frame, the
 * Peasant moves 19. At 240 apart the first approach reaches the sampled point within half a second. */
static edict_t *pur_begin(float gap, float buffer) {
    edict_t *a = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 0, 0);
    edict_t *v = make_combat_unit(MAKEFOURCC('h','p','e','a'), 220, gap, 0);
    a->collision = 31;
    a->unitinfo.MoveSpeed = 270;
    a->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90,
        .rangeBuffer = buffer, .cooldown = 1.35f, .damagePoint = 0.5f, .backswingPoint = 0.5f, .damageBase = 20,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    v->collision = 16;
    v->targtype = TARG_GROUND;
    v->s.player = 1;
    order_attack(a, v);
    return a;
}

static void pur_step(edict_t *a, float dx, float dy) {
    level.time += FRAMETIME;
    level.framenum++;
    a->goalentity->s.origin2.x += dx;
    a->goalentity->s.origin2.y += dy;
    a->currentmove->think(a);
}

TEST(wc3_pursuit, a_runner_can_be_hit_beyond_the_starting_reach) {
    edict_t *a = pur_begin(240, 250), *v = a->goalentity;
    FOR_LOOP(i, 5) pur_step(a, 19, 0);
    T_STREQ(a->currentmove->animation, "attack");
    T_ASSERT(v->s.origin2.x - a->s.origin2.x > 200);
    T_FEQ(v->health.value, 220, 0.01f);
    FOR_LOOP(i, 5) pur_step(a, 19, 0);
    T_ASSERT(v->health.value < 220);
    T_ASSERT(v->s.origin2.x - a->s.origin2.x > 300);
}

/* melee-reach.j case 15. The target starts running at the first attacked event. The second
 * swing should start outside 137, then land after another 95 units of travel. */
TEST(wc3_pursuit, the_chase_after_backswing_takes_a_fresh_look) {
    edict_t *a = pur_begin(130, 250), *v = a->goalentity;
    pur_step(a, 0, 0);
    uint32_t const first = a->unit_state->attack_hit_time;
    T_ASSERT(first > level.time);
    FOR_LOOP(i, 40) {
        pur_step(a, 19, 0);
        if (a->unit_state->attack_hit_time > first) break;
    }
    float const start = v->s.origin2.x - a->s.origin2.x, hp = v->health.value;
    T_ASSERT(a->unit_state->attack_hit_time > first);
    T_ASSERT(hp < 220);
    T_ASSERT(start > 137);
    FOR_LOOP(i, 5) pur_step(a, 19, 0);
    T_ASSERT(v->health.value < hp);
    T_FEQ(v->s.origin2.x - a->s.origin2.x, start + 95, 0.01f);
}

TEST(wc3_pursuit, a_turn_refreshes_the_point_before_the_old_one_is_reached) {
    edict_t *a = pur_begin(300, 250);
    vec2_t const old = a->goalentity->s.origin2;
    FOR_LOOP(i, 3) pur_step(a, 19, 0);
    FOR_LOOP(i, 2) pur_step(a, 0, 19);
    vec2_t const turn = a->goalentity->s.origin2;
    FOR_LOOP(i, 2) pur_step(a, 0, 19);
    T_ASSERT(Vector2_distance(&a->s.origin2, &old) <= 137);
    T_ASSERT(Vector2_distance(&a->s.origin2, &turn) > 137);
    pur_step(a, 0, 19);
    T_STREQ(a->currentmove->animation, "walk");
}

TEST(wc3_pursuit, reaching_the_old_point_cannot_bypass_the_buffer) {
    edict_t *a = pur_begin(240, 0);
    FOR_LOOP(i, 5) pur_step(a, 19, 0);
    T_STREQ(a->currentmove->animation, "walk");
}

/* The running target crosses the approach point during cooldown. In retail the attacker
 * stood there through recovery, then took a new look before walking again. */
TEST(wc3_pursuit, a_cooling_weapon_stops_at_the_pursuit_point) {
    edict_t *a = pur_begin(240, 250);
    a->unit_state->attack_cooldown_end_time = level.time + 1000;
    FOR_LOOP(i, 4) pur_step(a, 19, 0);
    float const x = a->s.origin2.x;
    T_FEQ(x, 108, 0.01f);
    FOR_LOOP(i, 5) pur_step(a, 19, 0);
    T_FEQ(a->s.origin2.x, x, 0.01f);
    T_STREQ(a->currentmove->animation, "stand ready");
    pur_step(a, 19, 0);
    T_STREQ(a->currentmove->animation, "walk");
    pur_step(a, 19, 0);
    T_ASSERT(a->s.origin2.x > x);
}

/* A look reached during cooldown cannot start a swing later from behind the runner. */
TEST(wc3_pursuit, a_chase_continued_during_cooldown_uses_the_next_point) {
    edict_t *a = pur_begin(160, 250);
    a->unit_state->attack_cooldown_end_time = level.time + 300;
    FOR_LOOP(i, 3) pur_step(a, 19, 0);
    T_STREQ(a->currentmove->animation, "walk");
}

TEST(wc3_pursuit, damage_still_checks_the_live_target) {
    edict_t *a = pur_begin(240, 100), *v = a->goalentity;
    FOR_LOOP(i, 5) pur_step(a, 19, 0);
    T_STREQ(a->currentmove->animation, "attack");
    FOR_LOOP(i, 5) pur_step(a, 19, 0);
    T_FEQ(v->health.value, 220, 0.01f);
}
#endif
