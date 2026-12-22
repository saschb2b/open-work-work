#ifdef BZ_TESTS
/*
 * t_attack_end_swing.c — a swing hits its whole damage point after it began, wherever it began (#3288,
 * docs/games/warcraft-3/attack-swing-rate.md).
 *
 * A swing or a shot whose weapon is ready on the very frame the attack animation ends starts from the move's endfunc.
 * The same frame then ran the new move's think, which counted a whole frame off the windup, so the hit came 0.1 s early:
 * a Mountain King with 120 agility (damage point 0.103 s) hit on the frame his swing began, and scripts heard the damage
 * before the attack. 1.29.2's hit comes the damage point after the swing (tools/parity/probes/running-cooldown.j). The
 * cases run through the real thinkers and every animation length around the cooldown.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define ENDSW_FOE 1 // player slot; the target's, at war with player 0
#define ENDSW_LIFE 100000.0f // hit points; the target's, far above what the swings take
#define ENDSW_SWINGS 4 // swings; how many each case times, the later ones start from the animation's end if any does
#define ENDSW_FRAMES 100 // frames; the longest a case runs, twice what the slowest one needs

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

/* The attack animation of every swing: test units have no model, so endsw_frame gives each swing this one. */
static animation_t endsw_anim = { .name = "attack" };
static UnitWeapons_t const endsw_weapons = { .attacksEnabled = 1 };

/* A unit of `player` on the ordinary thinker, without a weapon. */
static edict_t *endsw_unit(float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ENDSW_LIFE;
    unit->unit_state->armor_value = 0;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &endsw_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* One frame; a swing that started without an animation gets endsw_anim from its first frame. */
static void endsw_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && unit->currentmove && unit->currentmove->proc == CAbilityAttack &&
                  unit->currentmove->endfunc && !unit->animation) {
        unit->animation = &endsw_anim;
        unit->s.frame = endsw_anim.interval[0];
    }
}

/* Every hit of ENDSW_SWINGS swings with a `weapon` of `cool` and `point` ms under an attack animation of `length` ms: on the
 * first frame at or after the damage point. The backswing's end is set at the hit. */
static void endsw_check(weaponType_t weapon, uint32_t cool, uint32_t point, uint32_t length) {
    uint32_t swings = 0, hits = 0;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[ENDSW_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    endsw_anim.interval[0] = 0, endsw_anim.interval[1] = length;
    edict_t *unit = endsw_unit(0, 0), *target = endsw_unit(90.0f, ENDSW_FOE);
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = weapon, .damageBase = 10.0f, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = cool / 1000.0f, .damagePoint = point / 1000.0f, .backswingPoint = 0.1f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 9000.0f });
    unit->facing = 0.0f;
    order_attack(unit, target);
    uint32_t ready = unit->unit_state->attack_cooldown_end_time, back = unit->unit_state->attack_backswing_end_time;
    uint32_t due = 0;
    for (uint32_t i = 0; i < ENDSW_FRAMES && hits < ENDSW_SWINGS; i++) {
        endsw_frame();
        /* A hit and the next swing can share a frame: the hit belongs to the swing before. */
        if (unit->unit_state->attack_backswing_end_time != back) {
            back = unit->unit_state->attack_backswing_end_time, hits++;
            if (level.time < due || level.time >= due + FRAMETIME) fprintf(stderr, "t_attack_end_swing: animation %u ms, hit %u at %u, due %u\n", (unsigned)length, (unsigned)hits, (unsigned)level.time, (unsigned)due);
            T_ASSERT(due && level.time >= due && level.time < due + FRAMETIME);
        }
        if (unit->unit_state->attack_cooldown_end_time != ready) {
            ready = unit->unit_state->attack_cooldown_end_time, swings++;
            due = ready - cool + point;
        }
    }
    T_EQ(hits, ENDSW_SWINGS);
    T_ASSERT(swings >= hits);
}

/* A swing 0.3 s to its hit, once a second, under animations from shorter than the cooldown to longer. */
TEST(wc3_attack_end_swing, a_swing_hits_its_damage_point_after_it_began) {
    for (uint32_t length = 500; length <= 1500; length += 100) endsw_check(WPN_NORMAL, 1000, 300, length);
}

/* The Mountain King's case: a damage point just over one frame. The hit came on the swing's own frame. */
TEST(wc3_attack_end_swing, a_short_windup_does_not_hit_on_the_swings_own_frame) {
    for (uint32_t length = 500; length <= 1500; length += 100) endsw_check(WPN_NORMAL, 1000, 100, length);
}

/* A shot leaves its launcher the same way (attack_ranged_cooldown). */
TEST(wc3_attack_end_swing, a_shot_leaves_its_damage_point_after_it_began) {
    for (uint32_t length = 500; length <= 1500; length += 100) endsw_check(WPN_MISSILE, 1000, 300, length);
}
#endif
