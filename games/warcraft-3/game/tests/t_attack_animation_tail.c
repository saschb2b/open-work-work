#ifdef BZ_TESTS
/*
 * t_attack_animation_tail.c — an attacker plays its attack sequence to the sequence's end after the hit or the shot,
 * as 1.29.2 does (docs/games/warcraft-3/attack-swing-rate.md#the-attack-animation-after-the-hit).
 *
 * A missile attacker entered its "stand ready" recovery move at the shot (throw_missile), so the rest of its attack
 * sequence was cut where the projectile left: the Firelord's lava ball (Attack 1.167 s, dmgpt1 0.5) on Footman Frenzy
 * and a Forest Troll's spear (Attack - 1 1.5 s, dmgpt1 0.3). 1.29.2 plays the whole sequence when the target stands
 * still, cut only by the next swing, an order, or a chase. Covered through the real thinkers (G_RunEntities): a shot
 * and a melee swing whose sequences outlast damage point and backswing play to their end, then stand ready; the next
 * shot still comes with the cooldown when the sequence outlasts it; a move or a stop in the tail ends it at once.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define AAT(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AAT_FOE 1 // player slot; the target's, at war with player 0
#define AAT_LIFE 5000.0f // hit points; the target's, far above what the swings of one test take
#define AAT_HIT 10.0f // damage; the attacker's weapon base, one die of one side on top

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

/* The attack sequence of every swing: test units have no model, so aat_frame gives each swing this one. */
static animation_t aat_anim = { .name = "attack" };
static UnitWeapons_t const aat_weapons = { .attacksEnabled = 1 };

static void aat_begin(uint32_t swing_ms) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[AAT_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    aat_anim.interval[0] = 0, aat_anim.interval[1] = swing_ms;
}

/* A unit of `player` on the ordinary thinker, without a weapon. */
static edict_t *aat_unit(float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(AAT('n', 'f', 't', 'r'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AAT_LIFE;
    unit->unit_state->armor_value = 0;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &aat_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* An attacker at 0 with a `weapon` of `cool` s, its hit `dmgpt` s into the swing and `back` s of backswing after it,
 * ordered onto an idle target `gap` away. */
static edict_t *aat_attacker(weaponType_t weapon, float cool, float dmgpt, float back, edict_t **target) {
    edict_t *unit = aat_unit(0, 0);
    *target = aat_unit(weapon == WPN_NORMAL ? 90.0f : 300.0f, AAT_FOE);
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = weapon, .damageBase = AAT_HIT, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = cool, .damagePoint = dmgpt, .backswingPoint = back, .range = weapon == WPN_NORMAL ? 100.0f : 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 900.0f });
    order_attack(unit, *target);
    return unit;
}

/* In the attack move (the swing or the shot with its sequence), not its "stand ready" recovery. */
static bool aat_swinging(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack && unit->currentmove->endfunc;
}

/* One frame; a swing that started without an animation gets aat_anim from its first frame. */
static void aat_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && aat_swinging(unit) && !unit->animation) {
        unit->animation = &aat_anim;
        unit->s.frame = aat_anim.interval[0];
    }
}

/* Runs frames until `unit` swings (its weapon deadline moves); false if it does not within 2 s. */
static bool aat_until_swing(edict_t *unit) {
    uint32_t const last = unit->unit_state->attack_cooldown_end_time;
    FOR_LOOP(i, 20) {
        aat_frame();
        if (unit->unit_state->attack_cooldown_end_time != last) return true;
    }
    return false;
}

/* From a swing's first frame: how many frames it stays in its attack move, at most `max`. */
static int32_t aat_swing_frames(edict_t *unit, int32_t max) {
    FOR_LOOP(i, max) {
        aat_frame();
        if (!aat_swinging(unit)) return (int32_t)i + 1;
    }
    return max;
}

/* The Forest Troll's spear: a 1.5 s sequence, the shot 0.3 s in, 0.3 s of backswing, a 1.6 s cooldown. The unit
 * stays in its attack sequence until the sequence's end (frame 15) and stands ready only for the 0.1 s left; it left
 * the sequence at the shot, on the third frame. */
TEST(wc3_attack_animation_tail, a_shot_plays_its_attack_sequence_to_the_end) {
    edict_t *target, *unit;
    aat_begin(1500);
    unit = aat_attacker(WPN_MISSILE, 1.6f, 0.3f, 0.3f, &target);
    T_ASSERT(aat_until_swing(unit));
    T_EQ(aat_swing_frames(unit, 30), 15);
    T_STREQ(unit->currentmove->animation, "stand ready");
    T_ASSERT(aat_until_swing(unit)); /* the next shot on the cooldown */
}

/* The sequence keeps running in the tail: past the backswing (0.6 s) its frame still advances one tick at a time. */
TEST(wc3_attack_animation_tail, the_tail_of_a_shot_keeps_advancing_its_frame) {
    edict_t *target, *unit;
    aat_begin(1500);
    unit = aat_attacker(WPN_MISSILE, 1.6f, 0.3f, 0.3f, &target);
    T_ASSERT(aat_until_swing(unit));
    FOR_LOOP(i, 10) aat_frame();
    T_ASSERT(aat_swinging(unit));
    T_ASSERT(unit->animation == &aat_anim);
    T_EQ(unit->s.frame, 1000);
}

/* The Goblin Alchemist's swing: a 1.333 s sequence, the hit 0.35 s in, 0.65 s of backswing, a 2.5 s cooldown. */
TEST(wc3_attack_animation_tail, a_swing_plays_its_attack_sequence_to_the_end) {
    edict_t *target, *unit;
    aat_begin(1333);
    unit = aat_attacker(WPN_NORMAL, 2.5f, 0.35f, 0.65f, &target);
    T_ASSERT(aat_until_swing(unit));
    T_EQ(aat_swing_frames(unit, 30), 14);
    T_STREQ(unit->currentmove->animation, "stand ready");
}

/* A sequence longer than the cooldown: the next shot cuts it and comes with the cooldown, every tenth frame. */
TEST(wc3_attack_animation_tail, the_next_shot_cuts_a_longer_sequence) {
    edict_t *target, *unit;
    aat_begin(1500);
    unit = aat_attacker(WPN_MISSILE, 1.0f, 0.3f, 0.3f, &target);
    T_ASSERT(aat_until_swing(unit));
    FOR_LOOP(n, 4) {
        uint32_t const last = unit->unit_state->attack_cooldown_end_time;
        int32_t frames = 0;
        while (frames < 20 && unit->unit_state->attack_cooldown_end_time == last) aat_frame(), frames++;
        T_EQ(frames, 10);
    }
}

/* A move order in the tail (0.7 s, the backswing over) ends the sequence at once: the unit walks on the next frame. */
TEST(wc3_attack_animation_tail, a_move_in_the_tail_ends_the_sequence_at_once) {
    edict_t *target, *unit;
    vec2_t const away = { -400.0f, 0.0f };
    aat_begin(1500);
    unit = aat_attacker(WPN_MISSILE, 1.6f, 0.3f, 0.3f, &target);
    T_ASSERT(aat_until_swing(unit));
    FOR_LOOP(i, 7) aat_frame();
    T_ASSERT(aat_swinging(unit));
    T_ASSERT(unit_issueorder(unit, "move", &away));
    aat_frame();
    T_ASSERT(unit->currentmove && unit->currentmove->proc != CAbilityAttack);
    T_ASSERT(unit->animation != &aat_anim);
}

/* A stop in the tail ends it at once too: the unit stands. */
TEST(wc3_attack_animation_tail, a_stop_in_the_tail_ends_the_sequence_at_once) {
    edict_t *target, *unit;
    aat_begin(1500);
    unit = aat_attacker(WPN_MISSILE, 1.6f, 0.3f, 0.3f, &target);
    T_ASSERT(aat_until_swing(unit));
    FOR_LOOP(i, 7) aat_frame();
    T_ASSERT(aat_swinging(unit));
    T_ASSERT(unit_issueimmediateorder(unit, "stop"));
    T_ASSERT(!unit->currentmove || unit->currentmove->proc != CAbilityAttack);
    T_ASSERT(unit->animation != &aat_anim);
}

#include "attack_repeat_shot.inc"
#endif
