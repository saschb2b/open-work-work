#ifdef BZ_TESTS
/* #1149. A target that leaves weapon range after a hit is chased as soon as the backswing ends, during the weapon
 * cooldown, as in 1.29.2 (tools/parity/probes/attack-cooldown-chase.j): a Rock Golem (range 100, RngBuff 250,
 * cooldown 1.35, damage point and backswing 0.3) whose Peasant was put 200 beyond its edge at the hit walked from
 * 0.3 to 0.35 s after it, stopped 95 from it and swung on cooldown; a ranged troll (range 500, RngBuff 250, cooldown
 * 1.6) did the same and stopped at 494. The fixture has neither unit: their profiles go on a Footman and a Rifleman. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

#define CDC_TICKS 20 // ticks of 100 ms; past either weapon's cooldown

/* An attack animation that outlasts the backswing, so the swing's own move is still running after the hit. */
static animation_t cdc_anim = { .name = "attack", .interval = { 0, 2000 } };

/* The attacker with the measured profile, ordered onto a Peasant `edge` from its collision edge. */
static edict_t *cdc_attacker(uint32_t type, weaponType_t weapon, float range, float cooldown, float edge, edict_t **v) {
    edict_t *a = make_combat_unit(type, 420, 0, 0);
    unitAttack_t *atk = &a->unit_state->attack1;
    *v = make_combat_unit(MAKEFOURCC('h','p','e','a'), 220, 48 + edge, 0);
    a->collision = 32, (*v)->collision = 16, (*v)->targtype = TARG_GROUND;
    a->unitinfo.MoveSpeed = 270;
    atk->type = weapon == WPN_NORMAL ? ATK_NORMAL : ATK_PIERCE;
    atk->weapon = weapon, atk->targetsAllowed = WC3_TARGET_FLAG_GROUND;
    atk->range = range, atk->rangeBuffer = 250, atk->cooldown = cooldown;
    atk->damagePoint = 0.3f, atk->backswingPoint = 0.3f, atk->damageBase = 20;
    order_attack(a, *v);
    return a;
}

/* Run to the swing's damage point, put the Peasant `edge` beyond the attacker's edge and keep it there; the tick
 * after the damage point at which the attacker first walks, or -1. */
static int cdc_walk_tick(edict_t *a, edict_t *v, float edge) {
    int start = -1;
    FOR_LOOP(i, CDC_TICKS) {
        a->currentmove->think(a);
        if (start < 0 && a->unit_state->attack_backswing_end_time) /* set at the damage point or the shot */
            start = i;
        if (start >= 0) {
            v->s.origin2 = MAKE(vec2_t, a->s.origin2.x + 48 + edge, 0);
            if (!strcmp(a->currentmove->animation, "walk")) return i - start;
        }
        level.time += FRAMETIME;
    }
    return -1;
}

TEST(wc3_cooldown_chase, a_melee_attacker_chases_once_its_backswing_ends) {
    edict_t *v, *a = cdc_attacker(MAKEFOURCC('h','f','o','o'), WPN_NORMAL, 100, 1.35f, 92, &v);
    int const tick = cdc_walk_tick(a, v, 200);
    fprintf(stderr, "wc3_cooldown_chase: melee walks %d ticks after the hit\n", tick);
    /* 1.29.2: 0.3 to 0.35 s; this ran to the cooldown's end, 1.05 s after the hit. */
    T_ASSERT(tick >= 3 && tick <= 4);
}

TEST(wc3_cooldown_chase, a_melee_attacker_holds_through_its_backswing) {
    edict_t *v, *a = cdc_attacker(MAKEFOURCC('h','f','o','o'), WPN_NORMAL, 100, 1.35f, 92, &v);
    T_ASSERT(cdc_walk_tick(a, v, 200) >= 3);
}

TEST(wc3_cooldown_chase, a_long_attack_animation_does_not_cut_the_backswing_short) {
    edict_t *v, *a = cdc_attacker(MAKEFOURCC('h','f','o','o'), WPN_NORMAL, 100, 1.35f, 92, &v);
    a->currentmove->think(a); /* the swing starts, and selects its move's animation */
    T_STREQ(a->currentmove->animation, "attack");
    a->animation = &cdc_anim;
    level.time += FRAMETIME;
    int const tick = cdc_walk_tick(a, v, 200);
    fprintf(stderr, "wc3_cooldown_chase: animated melee walks %d ticks after the hit\n", tick);
    /* It walked off on the tick after the hit, inside the swing's move. */
    T_ASSERT(tick >= 3 && tick <= 4);
}

TEST(wc3_cooldown_chase, a_ranged_attacker_chases_once_its_backswing_ends) {
    edict_t *v, *a = cdc_attacker(MAKEFOURCC('h','r','i','f'), WPN_MISSILE, 500, 1.6f, 300, &v);
    int const tick = cdc_walk_tick(a, v, 600);
    fprintf(stderr, "wc3_cooldown_chase: ranged walks %d ticks after the shot\n", tick);
    T_ASSERT(tick >= 3 && tick <= 4);
}

TEST(wc3_cooldown_chase, inside_weapon_range_the_attacker_stands_through_its_cooldown) {
    edict_t *v, *a = cdc_attacker(MAKEFOURCC('h','f','o','o'), WPN_NORMAL, 100, 1.35f, 92, &v);
    /* 1.29.2's Golem stood with its target 96 away and swung on cooldown. */
    T_EQ(cdc_walk_tick(a, v, 96), -1);
}
#endif
