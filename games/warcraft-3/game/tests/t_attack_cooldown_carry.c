#ifdef BZ_TESTS
/*
 * t_attack_cooldown_carry.c — swings come one weapon cooldown apart on average, as 1.29.2's do, on a 100 ms frame
 * (#1702, docs/games/warcraft-3/attack-swing-rate.md).
 *
 * 1.29.2 (the discovery sweep's combat-attacks.j probe, #1702, EVENT_PLAYER_UNIT_ATTACKED on a paused Footman for 40 s):
 * each swing came exactly one cooldown after the one before, off its 0.03 s update grid: a Footman every 1.350 s, a
 * Paladin (2.0 s, 13 Agility) every 1.587/1.588 s, a Sorceress every 1.750 s. Open Work Work's started each swing on
 * the first 100 ms frame after the deadline and counted the next deadline from that frame, so every cooldown rounded
 * up: 1.400, 1.600, 1.800. Covered through the real thinkers (G_RunEntities): the deadlines carry the remainder, so
 * they lie exactly one cooldown apart and the swings average it, while each swing still starts on a frame.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define ACRY_FOE 1 // player slot; the target's, at war with player 0
#define ACRY_LIFE 100000.0f // hit points; the target's, as the probe's, far above what the swings take
#define ACRY_HIT 10.0f // damage; the weapon base, one die of one side on top
#define ACRY_SWINGS 24 // swings timed after the first, about 40 s of the slowest as in the probe
#define ACRY_MEAN_TOL 0.005f // seconds; the bound on the mean gap, below the probe's three decimals

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

/* The attack animation of every swing: test units have no model, so acry_frame gives each swing this one. */
static animation_t acry_anim = { .name = "attack", .interval = { 0, 600 } };
static UnitWeapons_t const acry_weapons = { .attacksEnabled = 1 };

/* A unit of `player` on the ordinary thinker, without a weapon. */
static edict_t *acry_unit(float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ACRY_LIFE;
    unit->unit_state->armor_value = 0;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &acry_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* An attacker at 0 facing its target 90 east, with a `weapon` that swings every `cool` s and hits `dmgpt` s in. */
static edict_t *acry_attacker(weaponType_t weapon, float cool, float dmgpt) {
    edict_t *unit = acry_unit(0, 0), *target = acry_unit(90.0f, ACRY_FOE);
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = weapon, .damageBase = ACRY_HIT, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = cool, .damagePoint = dmgpt, .backswingPoint = 0.1f, .range = weapon == WPN_NORMAL ? 100.0f : 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 9000.0f });
    unit->facing = 0.0f;
    order_attack(unit, target);
    return unit;
}

static bool acry_swinging(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack && unit->currentmove->endfunc;
}

/* One frame; a swing that started without an animation gets acry_anim from its first frame. */
static void acry_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && acry_swinging(unit) && !unit->animation) {
        unit->animation = &acry_anim;
        unit->s.frame = acry_anim.interval[0];
    }
}

/* Times ACRY_SWINGS swings after the first: each sets a new weapon deadline. Checks the deadlines lie `cool_ms` apart
 * (the carried remainder), each swing starts on a frame and the swings' frames average the cooldown. */
static void acry_check(uint32_t cool_ms, float mean_s) {
    edict_t *unit = NULL;
    uint32_t seen = 0, last, first_at = 0, at = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->s.player == 0 && ent->unit_state) unit = ent;
    T_NOT_NULL(unit);
    if (!unit) return;
    last = unit->unit_state->attack_cooldown_end_time;
    for (uint32_t i = 0; i < 40 * ACRY_SWINGS && seen <= ACRY_SWINGS; i++) {
        acry_frame();
        if (unit->unit_state->attack_cooldown_end_time == last) continue;
        if (seen) {
            uint32_t const gap = unit->unit_state->attack_cooldown_end_time - last;
            if (gap + 1 < cool_ms || gap > cool_ms + 1) fprintf(stderr, "t_attack_cooldown_carry: deadline %u came %u ms after the one before, cooldown %u\n", (unsigned)seen, (unsigned)gap, (unsigned)cool_ms);
            T_ASSERT(gap + 1 >= cool_ms && gap <= cool_ms + 1);
        } else
            first_at = level.time;
        at = level.time;
        T_EQ(at % FRAMETIME, 0u); /* the swing, its attack event and its animation start on a frame */
        last = unit->unit_state->attack_cooldown_end_time, seen++;
    }
    T_EQ(seen, (uint32_t)ACRY_SWINGS + 1);
    float const mean = (at - first_at) / 1000.0f / ACRY_SWINGS;
    fprintf(stderr, "t_attack_cooldown_carry: %u swings %.4f s apart, 1.29.2 %.4f s\n", (unsigned)ACRY_SWINGS, mean, mean_s);
    T_FEQ(mean, mean_s, ACRY_MEAN_TOL);
}

static void acry_begin(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[ACRY_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
}

/* A Footman's 1.35 s cooldown: 1.29.2 swung every 1.350 s, the engine every 1.400 s. */
TEST(wc3_attack_cooldown_carry, a_footman_swings_every_1_35_s) {
    acry_begin();
    acry_attacker(WPN_NORMAL, 1.35f, 0.5f);
    acry_check(1350, 1.350f);
}

/* The level-1 Paladin's 2.0 s cooldown with 13 Agility at 0.02 a point: 2.0 / 1.26, 1.29.2's 1.587 s. */
TEST(wc3_attack_cooldown_carry, agility_carries_its_fraction) {
    float const bonus = game.constants.agiAttackSpeedBonus;
    bool const loaded = game.constants.combatConstantsLoaded;
    edict_t *unit;
    acry_begin();
    game.constants.agiAttackSpeedBonus = 0.02f, game.constants.combatConstantsLoaded = true;
    unit = acry_attacker(WPN_NORMAL, 2.0f, 0.43f);
    unit->unit_state->hero.agi = 13;
    acry_check(1588, 1.5873f);
    game.constants.agiAttackSpeedBonus = bonus, game.constants.combatConstantsLoaded = loaded;
}

/* A Sorceress's 1.75 s missile: 1.29.2 shot every 1.750 s, the engine every 1.800 s. */
TEST(wc3_attack_cooldown_carry, a_missile_shoots_every_1_75_s) {
    acry_begin();
    acry_attacker(WPN_MISSILE, 1.75f, 0.75f);
    acry_check(1750, 1.750f);
}

#endif
