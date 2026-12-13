#ifdef BZ_TESTS
/*
 * t_attack_tick_wait.c — a swing's damage point and its recovery last whole ticks of their value (#923,
 * docs/games/warcraft-3/attack-swing-rate.md).
 *
 * The waits were float seconds counted down by 0.1 each 100 ms tick, and the subtraction drifted: a 0.3 s damage point
 * still had a few millionths of a second left after the third tick and landed on the fourth, and a 0.6 s recovery
 * took seven ticks, so a missile weapon with a 1.0 s cooldown and a 0.3 s damage point shot every 1.1 s. Values that
 * count down exactly (0.25, 0.5) were not affected. Covered through the real thinkers (G_RunEntities): a melee hit
 * three ticks into its swing, a missile shot every tenth tick, and a melee swing whose animation ends before the
 * cooldown waiting out a 0.6 s recovery in six ticks.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define TW(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TW_FOE 1 // player slot; the target's, at war with player 0
#define TW_LIFE 5000.0f // hit points; the target's, far above what the swings of one test take
#define TW_HIT 10.0f // damage; the attacker's weapon base, one die of one side on top
#define TW_SWINGS 6 // swings; how many each test times after the first

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

/* The attack animation of every swing: test units have no model, so tw_frame gives each swing this one. */
static animation_t tw_anim = { .name = "attack" };
static UnitWeapons_t const tw_weapons = { .attacksEnabled = 1 };

static void tw_begin(uint32_t swing_ms) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[TW_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    tw_anim.interval[0] = 0, tw_anim.interval[1] = swing_ms;
}

/* A unit of `player` on the ordinary thinker, without a weapon. */
static edict_t *tw_unit(float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(TW('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = TW_LIFE;
    unit->unit_state->armor_value = 0;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &tw_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* An attacker at 0 with a `weapon` of 1.0 s cooldown, its hit 0.3 s into the swing and 0.3 s of backswing after it,
 * ordered onto a target 90 away. */
static edict_t *tw_attacker(weaponType_t weapon, edict_t **target) {
    edict_t *unit = tw_unit(0, 0);
    *target = tw_unit(90.0f, TW_FOE);
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = weapon, .damageBase = TW_HIT, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.0f, .damagePoint = 0.3f, .backswingPoint = 0.3f, .range = weapon == WPN_NORMAL ? 100.0f : 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 9000.0f });
    order_attack(unit, *target);
    return unit;
}

static bool tw_swinging(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack && unit->currentmove->endfunc;
}

/* One frame; a swing that started without an animation gets tw_anim from its first frame. */
static void tw_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && tw_swinging(unit) && !unit->animation) {
        unit->animation = &tw_anim;
        unit->s.frame = tw_anim.interval[0];
    }
}

/* Runs frames until `unit` has started TW_SWINGS more swings after its first: the frame of each swing's start (its
 * weapon deadline moved) into `starts`, and into `hits` the first frame after it on which `target` took the hit or
 * the unit left the swing (a missile's release; the missile lands on that frame or the next, by entity order). */
static bool tw_time_swings(edict_t *unit, edict_t const *target, int32_t *starts, int32_t *hits) {
    uint32_t seen = 0, last = unit->unit_state->attack_cooldown_end_time;
    float life = target->health.value;
    FOR_LOOP(i, 20 * TW_SWINGS) {
        tw_frame();
        if (seen && hits[seen - 1] < 0 && (life - target->health.value >= TW_HIT || !tw_swinging(unit)))
            hits[seen - 1] = (int32_t)i;
        life = target->health.value;
        if (unit->unit_state->attack_cooldown_end_time == last) continue;
        last = unit->unit_state->attack_cooldown_end_time;
        hits[seen] = -1, starts[seen++] = (int32_t)i;
        if (seen > TW_SWINGS) return true;
    }
    return false;
}

/* Every swing timed after the first came `gap` frames after the one before, and its hit `hit` frames after it. */
static void tw_expect(int32_t const *starts, int32_t const *hits, int32_t gap, int32_t hit) {
    FOR_LOOP(i, TW_SWINGS) {
        if (starts[i + 1] - starts[i] != gap || hits[i] - starts[i] != hit)
            fprintf(stderr, "t_attack_tick_wait: swing %u came %d frames after the one before, its hit %d frames in\n", (unsigned)i, starts[i + 1] - starts[i], hits[i] - starts[i]);
        T_EQ(starts[i + 1] - starts[i], gap);
        T_EQ(hits[i] - starts[i], hit);
    }
}

/* A sword's 0.3 s damage point lands on the third tick of its swing; it landed on the fourth. The 1.3 s animation
 * outlasts the cooldown, so the next swing comes with the cooldown (#874). */
TEST(wc3_attack_tick_wait, a_damage_point_of_0_3_s_lands_on_the_third_tick) {
    edict_t *target, *unit;
    int32_t starts[TW_SWINGS + 1], hits[TW_SWINGS + 1];
    tw_begin(1300);
    unit = tw_attacker(WPN_NORMAL, &target);
    T_ASSERT(tw_time_swings(unit, target, starts, hits));
    tw_expect(starts, hits, 10, 3);
}

/* A missile weapon of 1.0 s cooldown shoots on every tenth tick: released on the third, then 0.7 s of recovery. It shot
 * on every eleventh (the release on the fourth, then seven ticks for the 0.6 s left). */
TEST(wc3_attack_tick_wait, a_missile_with_a_1_s_cooldown_shoots_on_every_tenth_tick) {
    edict_t *target, *unit;
    int32_t starts[TW_SWINGS + 1], hits[TW_SWINGS + 1];
    tw_begin(1300);
    unit = tw_attacker(WPN_MISSILE, &target);
    T_ASSERT(tw_time_swings(unit, target, starts, hits));
    tw_expect(starts, hits, 10, 3);
}

/* A swing whose 0.4 s animation ends before the cooldown waits out the 0.6 s left in six ticks of "stand ready". */
TEST(wc3_attack_tick_wait, a_short_swing_waits_out_its_recovery_in_whole_ticks) {
    edict_t *target, *unit;
    int32_t starts[TW_SWINGS + 1], hits[TW_SWINGS + 1];
    tw_begin(400);
    unit = tw_attacker(WPN_NORMAL, &target);
    T_ASSERT(tw_time_swings(unit, target, starts, hits));
    tw_expect(starts, hits, 10, 3);
}

#endif
