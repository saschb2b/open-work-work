#ifdef BZ_TESTS
/*
 * t_attack_kill_backswing.c — after the hit that kills its target, an attacker keeps its attack order and stands out
 * its backswing; only then does the order end (#1006, docs/games/warcraft-3/attack-swing-rate.md).
 *
 * 1.29.2, probes fightkill and fightkill2 (build/probe kit, a Footman of 0.5 s backswing ordered onto a Footman with a
 * few hit points): the order stayed `attack` until 0.5 s after the killing hit for a player's, a Neutral Hostile's
 * and a computer's unit, an attack-move went on 0.5 s after it, a Rifleman's order ended 0.7 s (its backswing) after
 * its shot, a target removed after a hit held the order to the same 0.5 s, the next enemy in range was acquired only
 * after it, and a move given 0.15 s after the kill moved the unit at once. The order ended on the killing frame here,
 * so a computer's unit walked home 0.5 s early.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define AKB(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AKB_FOE 1 // player slot; the targets', at war with player 0
#define AKB_FEW 5.0f // hit points; a target the first hit (11) kills
#define AKB_MANY 500.0f // hit points; a target that outlives every hit of a test
#define AKB_BACKSWING 500u // ms; the attacker's backSw1, a Footman's 0.5 s
#define AKB_FRAMES 60 // frames; the most any test waits for a hit

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

/* A Footman's 1.0 s swing: its 0.5 s damage point and 0.5 s backswing. Test units have no model (akb_frame). */
static animation_t akb_anim = { .name = "attack", .interval = { 0, 1000 } };
static UnitWeapons_t const akb_weapons = { .attacksEnabled = 1 };

static void akb_begin(void) {
    reset_entities();
    setup_test_world();
    G_ResetDeferredFrees();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[AKB_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
}

/* An unarmed unit of `player` with `life` on the ordinary thinker. */
static edict_t *akb_unit(float x, float y, uint32_t player, float life) {
    edict_t *unit = alloc_test_unit(AKB('h', 'f', 'o', 'o'), x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = life;
    unit->unit_state->armor_value = 0;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &akb_weapons;
    unit->runtime.acquisition_range = 500.0f;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* Player 0's attacker at the origin with a `weapon` of `cooldown` s, its hit 0.5 s into the swing and 0.5 s of
 * backswing after it; a missile flies at `speed`. */
static edict_t *akb_attacker(weaponType_t weapon, float cooldown, float speed) {
    edict_t *unit = akb_unit(0, 0, 0, AKB_MANY);
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = weapon, .damageBase = 10.0f, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = cooldown, .damagePoint = 0.5f, .backswingPoint = AKB_BACKSWING / 1000.0f, .range = weapon == WPN_NORMAL ? 100.0f : 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = speed });
    return unit;
}

static bool akb_attacking(edict_t const *unit) { return unit->currentmove && unit->currentmove->proc == CAbilityAttack; }

/* One frame; a swing that started without an animation gets akb_anim from its first frame. */
static void akb_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && akb_attacking(unit) && unit->currentmove->endfunc && !unit->animation) {
        unit->animation = &akb_anim;
        unit->s.frame = akb_anim.interval[0];
    }
}

/* Runs frames until `target` lost life or died; the frame's time, 0 when it never did. */
static uint32_t akb_until_hit(edict_t const *target) {
    float const life = target->health.value;
    FOR_LOOP(i, AKB_FRAMES) {
        akb_frame();
        if (M_IsDead((edict_t *)target) || target->health.value < life) return level.time;
    }
    return 0;
}

/* The attack order holds through the frames before `end` and is gone on the frame of `end`. */
static void akb_expect_held_until(edict_t const *unit, uint32_t end) {
    while (level.time + FRAMETIME < end) {
        akb_frame();
        T_ASSERT(akb_attacking(unit));
    }
    akb_frame();
    T_EQ(level.time, end);
    T_ASSERT(!akb_attacking(unit));
}

/* fightkill s2: a player's Footman killed its target at 3.297 and showed `attack` until 3.703, no order at 3.805. */
TEST(wc3_attack_kill_backswing, a_kill_holds_the_attack_order_through_the_backswing) {
    akb_begin();
    edict_t *unit = akb_attacker(WPN_NORMAL, 1.35f, 0), *target = akb_unit(90, 0, AKB_FOE, AKB_FEW);
    vec2_t const at = unit->s.origin2;
    order_attack(unit, target);
    uint32_t const hit = akb_until_hit(target);
    T_ASSERT(hit && M_IsDead(target));
    T_ASSERT(akb_attacking(unit));
    akb_expect_held_until(unit, hit + AKB_BACKSWING);
    T_ASSERT(Vector2_distance(&unit->s.origin2, &at) < 1.0f);
}

/* fightkill2 s4: a move given 0.15 s after the kill took over at once; the unit walked from the next frame. */
TEST(wc3_attack_kill_backswing, a_new_order_cuts_the_held_backswing) {
    akb_begin();
    edict_t *unit = akb_attacker(WPN_NORMAL, 1.35f, 0), *target = akb_unit(90, 0, AKB_FOE, AKB_FEW);
    vec2_t const away = { -300, 0 };
    order_attack(unit, target);
    T_ASSERT(akb_until_hit(target) && M_IsDead(target));
    akb_frame();
    T_ASSERT(akb_attacking(unit));
    T_ASSERT(unit_issueorder(unit, "move", &away));
    T_ASSERT(unit->currentmove && unit->currentmove->proc == CAbilityMove);
    akb_frame();
    akb_frame();
    T_ASSERT(unit->s.origin2.x < -1.0f);
}

/* fightkill2 s2: the next enemy in range was acquired 0.35 s after the held order ended (3.703), not at the kill. */
TEST(wc3_attack_kill_backswing, the_next_target_is_acquired_after_the_backswing) {
    akb_begin();
    edict_t *unit = akb_attacker(WPN_NORMAL, 1.35f, 0), *target = akb_unit(90, 0, AKB_FOE, AKB_FEW);
    edict_t *next = akb_unit(0, 150, AKB_FOE, AKB_MANY);
    order_attack(unit, target);
    uint32_t const hit = akb_until_hit(target);
    T_ASSERT(hit && M_IsDead(target));
    while (level.time + FRAMETIME < hit + AKB_BACKSWING) {
        akb_frame();
        T_ASSERT(unit->goalentity != next);
    }
    FOR_LOOP(i, (AI_ACQUIRE_INTERVAL + AKB_BACKSWING) / FRAMETIME) {
        if (unit->goalentity == next) break;
        akb_frame();
    }
    T_ASSERT(unit->goalentity == next && akb_attacking(unit));
    T_ASSERT(level.time <= hit + AKB_BACKSWING + AI_ACQUIRE_INTERVAL);
}

/* fightkill2 s1: a target removed 0.06 s after a hit at 3.344 left the order `attack` until 3.805, none at 3.906. */
TEST(wc3_attack_kill_backswing, a_removed_target_holds_the_backswing) {
    akb_begin();
    edict_t *unit = akb_attacker(WPN_NORMAL, 1.35f, 0), *target = akb_unit(90, 0, AKB_FOE, AKB_MANY);
    order_attack(unit, target);
    uint32_t const hit = akb_until_hit(target);
    T_ASSERT(hit && !M_IsDead(target));
    G_DeferFreeEdict(target);
    G_RunDeferredFrees();
    T_ASSERT(!target->inuse);
    akb_expect_held_until(unit, hit + AKB_BACKSWING);
}

/* A missile still flying when its target dies of another hand: the shooter stands out the backswing of its shot, as
 * fightkill s3's Rifleman stood 0.7 s after it, and the missile lands on nothing. */
TEST(wc3_attack_kill_backswing, a_target_killed_under_a_flying_missile_holds_the_backswing) {
    akb_begin();
    edict_t *unit = akb_attacker(WPN_MISSILE, 5.0f, 200.0f), *target = akb_unit(500, 0, AKB_FOE, AKB_MANY);
    edict_t *other = akb_unit(400, 100, 0, AKB_MANY);
    uint32_t shot = 0;
    order_attack(unit, target);
    FOR_LOOP(i, AKB_FRAMES) {
        uint32_t const before = unit->unit_state->attack_backswing_end_time;
        akb_frame();
        if (unit->unit_state->attack_backswing_end_time != before) { shot = level.time; break; }
    }
    T_ASSERT(shot);
    T_Damage(target, other, 10000);
    T_ASSERT(M_IsDead(target));
    akb_expect_held_until(unit, shot + AKB_BACKSWING);
    FOR_LOOP(i, 30) akb_frame();
    T_ASSERT(!akb_attacking(unit));
    T_EQ(unit->health.value, AKB_MANY);
}

/* A missile that lands after the backswing ran out ends the order on the frame of the kill, as before. */
TEST(wc3_attack_kill_backswing, a_missile_landing_after_the_backswing_ends_the_order_at_once) {
    akb_begin();
    edict_t *unit = akb_attacker(WPN_MISSILE, 5.0f, 200.0f), *target = akb_unit(500, 0, AKB_FOE, AKB_FEW);
    order_attack(unit, target);
    FOR_LOOP(i, AKB_FRAMES) {
        akb_frame();
        if (M_IsDead(target)) break;
        T_ASSERT(akb_attacking(unit));
    }
    T_ASSERT(M_IsDead(target));
    T_ASSERT(unit->unit_state->attack_backswing_end_time < level.time);
    T_ASSERT(!akb_attacking(unit));
}

#endif
