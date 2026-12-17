#ifdef BZ_TESTS
/*
 * t_attack_swing_rate.c — a unit whose attack animation outlasts its weapon cooldown swings once per cooldown (#874,
 * docs/games/warcraft-3/attack-swing-rate.md).
 *
 * A swing ended at its animation's end (the attack move's endfunc), so a creep Blademaster at level 10 (Cool1 1.77, 39
 * agility: 0.994 s) whose Attack sequence lasts 1.167 s swung about every 1.2 s: in
 * tools/parity/probes/ai-cast-wind-walk-after.j his Footman lost life in each of 1.29.2's first six seconds and in five
 * of ours. Covered through the real thinkers (G_RunEntities): a 1.0 s cooldown under a 1.167 s animation, a hero's
 * agility shortening the cooldown, a backswing cut short by the next swing, and an animation
 * shorter than the cooldown waiting in "stand ready" as before. A shot already enters recovery at release.
 *
 * Swings start on a 100 ms tick, the first at or after the weapon's deadline: 0.994 s apart in 1.29.2, 1.0 s here. A
 * wait counted down in float seconds can take a tick more than its value (a 0.3 s damage point lands on the fourth
 * tick), so these tests pick timings that count down exactly.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define SR(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SR_FOE 1 // player slot; the target's, at war with player 0
#define SR_LIFE 5000.0f // hit points; the target's, far above what the swings of one test take
#define SR_HIT 10.0f // damage; the attacker's weapon base, one die of one side on top
#define SR_SWING 1167 // ms; the attack animation, as long as the Blademaster's Attack sequence
#define SR_SWINGS 8 // swings; how many each test times after the first

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

/* The attack animation of every swing: test units have no model, so sr_frame gives each swing this one. */
static animation_t sr_anim = { .name = "attack" };
static UnitWeapons_t const sr_weapons = { .attacksEnabled = 1 };

static void sr_begin(uint32_t swing_ms) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[SR_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    sr_anim.interval[0] = 0, sr_anim.interval[1] = swing_ms;
}

/* A unit of `player` on the ordinary thinker, without a weapon. */
static edict_t *sr_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = SR_LIFE;
    unit->unit_state->armor_value = 0;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &sr_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* An attacker at 0 whose weapon swings every `cool` s, its hit `dmgpt` s into the swing and `back` s of backswing
 * after it, ordered onto a target 90 away. */
static edict_t *sr_attacker(float cool, float dmgpt, float back, edict_t **target) {
    edict_t *unit = sr_unit(SR('h', 'f', 'o', 'o'), 0, 0);
    *target = sr_unit(SR('h', 'f', 'o', 'o'), 90.0f, SR_FOE);
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = SR_HIT, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = cool, .damagePoint = dmgpt, .backswingPoint = back, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    order_attack(unit, *target);
    return unit;
}

static bool sr_swinging(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack && unit->currentmove->endfunc;
}

/* One frame; a swing that started without an animation gets sr_anim from its first frame. */
static void sr_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && sr_swinging(unit) && !unit->animation) {
        unit->animation = &sr_anim;
        unit->s.frame = sr_anim.interval[0];
    }
}

/* Runs frames until `unit` has started SR_SWINGS more swings after its first and puts their weapon deadlines into
 * `ends`: each swing sets one, its cooldown after the swing's (backdated) start. Says whether all of them came. */
static bool sr_time_swings(edict_t *unit, uint32_t *ends) {
    uint32_t seen = 0, last = unit->unit_state->attack_cooldown_end_time;
    FOR_LOOP(i, 20 * SR_SWINGS) {
        sr_frame();
        if (unit->unit_state->attack_cooldown_end_time == last) continue;
        last = ends[seen++] = unit->unit_state->attack_cooldown_end_time;
        if (seen > SR_SWINGS) return true;
    }
    return false;
}

/* The gaps (ms) between the swings sr_time_swings timed all lie in [lo, hi]. */
static void sr_expect_gaps(uint32_t const *ends, uint32_t lo, uint32_t hi) {
    FOR_LOOP(i, SR_SWINGS) {
        uint32_t const gap = ends[i + 1] - ends[i];
        if (gap < lo || gap > hi) fprintf(stderr, "t_attack_swing_rate: swing %u came %u ms after the one before\n", (unsigned)i + 1, (unsigned)gap);
        T_ASSERT(gap >= lo && gap <= hi);
    }
}

/* A Footman's 1.0 s swing under a 1.167 s animation lands once a second, not every 1.2 s at the animation's end. */
TEST(wc3_attack_swing_rate, a_swing_longer_than_the_cooldown_hits_once_per_cooldown) {
    edict_t *target, *unit;
    uint32_t ends[SR_SWINGS + 1], hits = 0;
    float life;
    sr_begin(SR_SWING);
    unit = sr_attacker(1.0f, 0.25f, 0.25f, &target);
    T_ASSERT(sr_time_swings(unit, ends));
    sr_expect_gaps(ends, 1000, 1000);
    FOR_LOOP(i, 30) { /* 3 s: three hits; the Footman regenerates a little each frame */
        life = target->health.value;
        sr_frame();
        hits += life - target->health.value >= SR_HIT;
    }
    T_EQ(hits, 3);
}

/* The issue's scene: Cool1 1.77 and 39 agility at 0.02 a point, 1.77 / 1.78 = 0.994 s, so a swing on every tenth
 * tick. */
TEST(wc3_attack_swing_rate, agility_shortens_the_swing_below_its_animation) {
    float const bonus = game.constants.agiAttackSpeedBonus;
    bool const loaded = game.constants.combatConstantsLoaded;
    edict_t *target, *unit;
    uint32_t ends[SR_SWINGS + 1];
    sr_begin(SR_SWING);
    game.constants.agiAttackSpeedBonus = 0.02f, game.constants.combatConstantsLoaded = true;
    unit = sr_attacker(1.77f, 0.25f, 0.25f, &target);
    unit->unit_state->hero.agi = 39;
    T_ASSERT(sr_time_swings(unit, ends));
    sr_expect_gaps(ends, 994, 1000);
    game.constants.agiAttackSpeedBonus = bonus, game.constants.combatConstantsLoaded = loaded;
}

/* Measured in 1.29.2 (td-wave.j and the equivalent melee pair): backswing never delays the
 * next swing on a continuing target. Melee cool=0.5, dmgpt=0.25, backSw=0.55 swung every 0.500 s;
 * ranged cool=0.1, dmgpt=0.3, backSw=0.3 or 0.8 swung every 0.320 s; cool=0.4 swung every 0.400 s. */
TEST(wc3_attack_swing_rate, backswing_does_not_delay_the_next_swing) {
    edict_t *target, *unit;
    uint32_t ends[SR_SWINGS + 1];
    sr_begin(SR_SWING);
    unit = sr_attacker(0.5f, 0.25f, 0.55f, &target);
    T_ASSERT(sr_time_swings(unit, ends));
    sr_expect_gaps(ends, 500, 500);
}

/* A model without a finite sequence enters recovery at damage point. It has the same
 * deadlines as a model still playing Attack, even if cooldown expires on the hit's tick. */
TEST(wc3_attack_swing_rate, a_short_sequence_repeats_twenty_ms_after_its_hit) {
    edict_t *target;
    uint32_t ends[SR_SWINGS + 1];
    sr_begin(0);
    edict_t *unit = sr_attacker(0.1f, 0.5f, 0.8f, &target);
    T_ASSERT(sr_time_swings(unit, ends));
    sr_expect_gaps(ends, 520, 520);
    T_ASSERT(target->health.value < SR_LIFE - (SR_SWINGS - 1) * SR_HIT);
}

TEST(wc3_attack_swing_rate, fast_tower_cooldown_below_damage_point_cuts_backswing) {
    edict_t *target, *unit;
    uint32_t ends[SR_SWINGS + 1];
    sr_begin(SR_SWING);
    unit = sr_unit(SR('h', 'c', 't', 'w'), 0, 0);
    unit->aiflags |= AI_IMMOBILE;
    target = sr_unit(SR('h', 'f', 'o', 'o'), 300.0f, SR_FOE);
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_CHAOS, .weapon = WPN_MSPLASH, .damageBase = SR_HIT,
        .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 0.1f, .damagePoint = 0.3f, .backswingPoint = 0.8f,
        .range = 800.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 700.0f });
    order_attack(unit, target);
    T_ASSERT(sr_time_swings(unit, ends));
    sr_expect_gaps(ends, 320, 320);
}

/* An animation shorter than the cooldown: the unit stands ready after it and swings once per cooldown, as before. */
TEST(wc3_attack_swing_rate, a_short_swing_stands_ready_until_the_cooldown) {
    edict_t *target, *unit;
    uint32_t ends[SR_SWINGS + 1];
    bool stood = false;
    sr_begin(600);
    unit = sr_attacker(1.0f, 0.25f, 0.25f, &target);
    FOR_LOOP(i, 15) {
        sr_frame();
        stood |= unit->currentmove && !strcmp(unit->currentmove->animation, "stand ready");
    }
    T_ASSERT(stood);
    T_ASSERT(sr_time_swings(unit, ends));
    sr_expect_gaps(ends, 1000, 1000);
}

#endif
