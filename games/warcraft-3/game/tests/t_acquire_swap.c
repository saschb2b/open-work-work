#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"

/* acquire-swap.j. A fired shot is cooling down when the two paused Footmen swap places. */
static void swap_shot(float range, float distance, bool ordered, bool change) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    edict_t *u = boulder_unit(range == 600 ? "odoc" : "hwat", 0, 0);
    edict_t *a = boulder_unit("hfoo", 1, 200), *b = boulder_unit("hfoo", 1, 700);
    G_SetUnitFlag(a, UNIT_FLAG_PAUSED, true);
    G_SetUnitFlag(b, UNIT_FLAG_PAUSED, true);
    u->unit_state->attack1.weapon = WPN_MISSILE;
    u->unit_state->attack1.range = range;
    u->unit_state->attack1.rangeBuffer = 250;
    u->unit_state->attack1.projectile.speed = 900;
    if (ordered) T_ASSERT(unit_issuetargetorder(u, "attack", a));
    else order_attack(u, a);
    T_ASSERT(u->goalentity == a);
    u->unit_state->attack_cooldown_end_time = level.time + 1000;
    a->s.origin2.x = distance;
    b->s.origin2.x = 200;
    gi.LinkEntity(a);
    gi.LinkEntity(b);
    do {
        level.time += FRAMETIME;
    } while (!G_ShouldAcquireThisFrame(u));
    u->currentmove->think(u);
    T_ASSERT(u->goalentity == (change ? b : a));
    T_EQ(u->unit_state->attack_cooldown_end_time, 2000);
}

TEST(wc3_acquire_swap, elemental) { swap_shot(300, 450, false, true); }
TEST(wc3_acquire_swap, doctor) { swap_shot(600, 750, false, true); }
TEST(wc3_acquire_swap, still_in_range) { swap_shot(600, 600, false, false); }
TEST(wc3_acquire_swap, explicit_attack) { swap_shot(600, 750, true, false); }

/* Move on EVENT_UNIT_ATTACKED instead of between shots. Only a launch starts the backswing. */
static void swap_windup(float distance, bool fired) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *u = boulder_unit("odoc", 0, 0), *a = boulder_unit("hfoo", 1, 200);
    unitAttack_t *atk = &u->unit_state->attack1;
    atk->range = 600;
    atk->rangeBuffer = 250;
    atk->weapon = WPN_MISSILE;
    atk->projectile.speed = 900;
    atk->backswingPoint = 0.5f;
    order_attack(u, a);
    u->currentmove->think(u);
    T_ASSERT(u->wait > 0);
    a->s.origin2.x = distance;
    FOR_LOOP(i, 4) {
        level.time += FRAMETIME;
        u->currentmove->think(u);
    }
    T_ASSERT((u->unit_state->attack_backswing_end_time > level.time) == fired);
}

TEST(wc3_acquire_swap, fleeing_inside_buffer) { swap_windup(750, true); }
TEST(wc3_acquire_swap, fleeing_beyond_buffer) { swap_windup(900, false); }
#endif
