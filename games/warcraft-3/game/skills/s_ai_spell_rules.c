/*
 * s_ai_spell_rules.c -- when a computer's unit or a creep finds a spell worth it in a fight (#3255, #2345, #1247, #584).
 *
 * One function for each rule of 1.29.2's program, whose address stands beside it; ai-spell-rules.j and ai-spell-crowds.j
 * confirm most of them in the game (docs/games/warcraft-3/ai-spell-rules.md). s_ai_notice.c says when a rule is asked.
 * Ours cast at whomever the unit was attacking, so a Shaman hexed every Footman and a Raider netted a Hero.
 */
#include "skills/s_ai_cast.h"
#include "skills/s_ai_crowd.h"
#include "skills/s_ai_spell_rules.h"
#include "skills/s_forked_lightning.h"
#include "skills/s_skills.h"
#include "ai/bot_enemy.h"
#include "units/buff_filter.h"

#include <math.h>

/* All numbers here are 1.29.2's own, read in its program. */
#define RULE_PRESSED 400.0f // hit points of a caster that is struck itself; under it a spell is worth fewer enemies
#define RULE_BOLT_SHARE 0.6f // of a bolt's damage, which such a caster must not waste on less
#define RULE_BOLT_LEAST 50.0f // hit points over a bolt's damage from which on an enemy is worth it
#define RULE_BOLT_MOST 150.0f // hit points over a bolt's damage up to which he will soon be dead
#define RULE_STRONG 450.0f // hit points; over them an enemy is worth Hex, Banish and Polymorph, and Sleep for a friend
#define RULE_MAGE 100.0f // mana from which on an enemy is worth Polymorph
#define RULE_CASTER 75.0f // mana from which on an enemy's spells are worth stopping
#define RULE_LAST 100.0f // hit points; a Hero is worth Cripple up to them, others are worth Silence, Haze and Sleep from them on
#define RULE_WIND 400.0f // hit points, over which an enemy is worth a Cyclone
#define RULE_WEAK 50.0f // hit points, over which an enemy is worth Cripple
#define RULE_BLOWS 14.0f // damage a second of the enemy's own weapon that is worth halving
#define RULE_NET_HERO 300.0f // hit points, under which a Hero is worth a net
#define RULE_NET_STRONG 700.0f // hit points, over which one who fights hand to hand is
#define RULE_NET_WEAK 200.0f // hit points, up to which one who does not fight is
#define RULE_NEAR 200.0f // world units of a weapon's range; up to them it strikes hand to hand
#define RULE_ROOTS_LIFE 200.0f // hit points of a caster that needs its attacker held, or a third of its life
#define RULE_SLEEP_LIFE 200.0f // hit points, from which on one who is no Hero is worth Sleep
#define RULE_SLEEP_LEVEL 6 // of a creep, from which on a better Sleep is for it
#define RULE_SLEEP_RADIUS 1000.0f // world units round the caster, to a unit's edge, for who else fights (#1684: 1031 of a Footman, not 1032)
#define RULE_SUMMON_SHARE 0.6f // of what Purge does to a summoned unit, which must not be wasted on less
#define RULE_BURN_HERO 50.0f // mana from which on a Hero is worth Mana Burn
#define RULE_DOOM_LIFE 400.0f // whole life from which on a unit is worth Doom
#define RULE_DOOM_SECONDS 5.0f // of Doom's damage, after which it has to be dead
#define RULE_DOOM_RADIUS 800.0f // world units round the caster for the enemies the Doom Guard shall fight
#define RULE_POISON_MOST 2000.0f // hit points over a slow spell's damage up to which a Hero is worth it
#define RULE_POISON_REACH 100.0f // world units beyond the cast range, how far the caster walks for a Hero
#define RULE_SHADOW_LEAST 200.0f // hit points over Shadow Strike's damage from which on others are worth it
#define RULE_SHADOW_MOST 400.0f // hit points over it up to which they are
#define RULE_CHARM 400.0f // hit points from which on a unit is worth having
#define RULE_GOLD 600.0f // hit points from which on it is worth turning into gold
#define RULE_TAUNT 300.0f // hit points a unit needs to call the enemies to itself
#define RULE_CROWD 3 // enemies who are worth an area
#define RULE_STAY 2 // enemies who stand still where a fire falls
#define RULE_STARS 5 // enemies who are worth Starfall, Stampede and Monsoon
#define RULE_SWARM 8 // fighters who are worth a Locust Swarm
#define RULE_FOG_FRIENDS 2 // friends round the caster who have to pass the tower
#define RULE_FIGHT_RADIUS 500.0f // world units round one who fights, to the others' edges
#define RULE_HALF 0.5f // of a caster's life, at which it needs help itself
#define RULE_FLEE_SHARE (1.0f / 3.0f) // of a caster's life, under which it gets away
#define RULE_FLEE_LIFE 200.0f // hit points, under which it does so whatever its whole life
#define RULE_ROAR_LIFE 200.0f // hit points from which on an enemy is worth a Roar
#define RULE_ROAR_CHANCE 0.1f // of a Roar at each notice; it is asked at every blow round the caster

/* armorType_t in unitState_t.defense_type, which a tree is not for (0xcb56b0). */
enum { RULE_ARMOR_SMALL = 0, RULE_ARMOR_HERO = 5 };

static bool rule_hero(edict_t const *unit) { return G_UnitIsHero(unit) && !(unit->aiflags & AI_ILLUSION); }
static bool rule_own(aiNotice_t const *told) { return told->mate == told->caster; }
static bool rule_pressed(aiNotice_t const *told) { return rule_own(told) && told->caster->health.value < RULE_PRESSED; }
static float rule_data(aiNotice_t const *told, uint32_t index) { return S_SpellData(told->code, told->level, index); }

static aiCrowd_t rule_round(aiNotice_t const *told, edict_t const *middle) {
    float const area = S_SpellNumber(told->code, ABILITY_NUMBER_AREA, told->level);
    return S_AICrowd(told->caster, &middle->s.origin2, area, false);
}

static unitAttack_t const *rule_weapon(edict_t const *unit) {
    uint32_t const on = S_UnitWeaponsOn(unit);
    return on & 1u ? &unit->unit_state->attack1 : on & 2u ? &unit->unit_state->attack2 : NULL;
}

static bool rule_within(aiNotice_t const *told, float more) {
    return S_SpellTargetInRange(told->caster, told->enemy, S_SpellRange(told->code, told->level) + more);
}

/* ---- at one enemy ---- */

/* Storm Bolt, Hurl Boulder, Firebolt and Frost Bolt (0xcae8e0): a Hero, or one who will soon be dead, for the caster alone. */
static bool rule_bolt(aiNotice_t const *told) {
    float const life = told->enemy->health.value, harm = rule_data(told, 1);
    if (rule_hero(told->enemy)) return true;
    if (!rule_own(told)) return false;
    return rule_pressed(told) ? life >= RULE_BOLT_SHARE * harm : life >= harm + RULE_BOLT_LEAST && life <= harm + RULE_BOLT_MOST;
}

/* Hex and Banish (0xcb2590, 0xcadfe0). */
static bool rule_strong(aiNotice_t const *told) { return !rule_hero(told->enemy) && told->enemy->health.value > RULE_STRONG; }

/* Polymorph (0xcae7b0): a caster, or a strong one while the mana is full. */
static bool rule_polymorph(aiNotice_t const *told) {
    edict_t const *own = told->caster;
    return told->enemy->mana.value >= RULE_MAGE || (told->enemy->health.value > RULE_STRONG && own->mana.value >= own->mana.max_value);
}

/* Cyclone and the Wand of the Wind (0xcb51e0). */
static bool rule_wind(aiNotice_t const *told) { return !rule_hero(told->enemy) && told->enemy->health.value > RULE_WIND; }

/* Cripple (0xcb0750): one whose blows are worth halving. */
static bool rule_cripple(aiNotice_t const *told) {
    edict_t const *foe = told->enemy;
    if (rule_hero(foe) ? foe->health.value > RULE_LAST : foe->health.value <= RULE_WEAK) return false;
    unitAttack_t const *blow = S_UnitWeaponsOn(foe) & 1u ? &foe->unit_state->attack1 : NULL;
    if (!blow || blow->cooldown <= 0.0f) return false;
    float const least = blow->damageBase + blow->temporaryDamageBonus + blow->numberOfDice, dice = (float)blow->numberOfDice;
    return (least + dice * (MAX(1.0f, (float)blow->sidesPerDie) - 1.0f) * 0.5f) / blow->cooldown >= RULE_BLOWS;
}

/* Ensnare (0xcb23b0): whatever flies, a strong one who fights hand to hand and a weak one who runs. A creep that fights throws
 * it at whom it sees come, without a further question (0xcb2060, #3255). */
static bool rule_net(aiNotice_t const *told) {
    edict_t const *foe = told->enemy;
    unitAttack_t const *weapon = rule_weapon(foe);
    if (told->came)
        return told->caster->s.player >= PLAYER_NEUTRAL_AGGRESSIVE && (!unit_has_attack(told->caster) || S_UnitAttackTarget(told->caster));
    if (rule_hero(foe) && foe->health.value >= RULE_NET_HERO) return false;
    if (G_UnitTargetType(foe) == TARG_AIR) return true;
    if (foe->s.player >= PLAYER_NEUTRAL_AGGRESSIVE) return false;
    if (foe->health.value > RULE_NET_STRONG) return weapon && weapon->range <= RULE_NEAR;
    return foe->health.value <= RULE_NET_WEAK && (!weapon || !S_UnitAttackTarget(foe));
}

/* Entangling Roots (0xcb5290): a Hero, whoever strikes a caster in need, or one whom they nearly kill. */
static bool rule_roots(aiNotice_t const *told) {
    float const life = told->enemy->health.value, own = told->caster->health.value;
    float const harm = rule_data(told, 1) * S_SpellDuration(told->code, told->level, false);
    if (G_UnitIsHero(told->enemy)) return true;
    if (rule_own(told) && (own <= RULE_ROOTS_LIFE || own <= told->caster->health.max_value / 3.0f)) return true;
    return life >= harm * 0.5f && life <= harm;
}

/* Sleep (0xcb11f0): only where at least one more fights on. Workers do not count. */
static bool rule_sleep(aiNotice_t const *told) {
    edict_t const *foe = told->enemy;
    if (foe->health.value < (rule_hero(foe) ? RULE_LAST : rule_own(told) ? RULE_SLEEP_LIFE : RULE_STRONG)) return false;
    if (told->level > 1 && foe->s.player >= PLAYER_NEUTRAL_AGGRESSIVE && G_BotUnitLevel(foe) < RULE_SLEEP_LEVEL) return false;
    aiCrowd_t const crowd = S_AICrowd(told->caster, &told->caster->s.origin2, RULE_SLEEP_RADIUS, false);
    return crowd.armed >= crowd.asleep + 2;
}

/* Purge (0xcb2660): a summoned unit it nearly kills, or one who has to come close to strike. */
static bool rule_purge(aiNotice_t const *told) {
    unitAttack_t const *weapon = rule_weapon(told->enemy);
    if (S_UnitIsSummoned(told->enemy)) return told->enemy->health.value >= RULE_SUMMON_SHARE * rule_data(told, 3);
    return !G_CountBuffs(told->enemy, &(buffFilter_t){ .sides = WC3_STATUS_BUFF_NEGATIVE, .auto_dispel = true }) &&
        (!weapon || weapon->range < RULE_NEAR);
}

/* Drunken Haze and Silence (0xbbaf10). */
static bool rule_mute(aiNotice_t const *told) {
    return !rule_hero(told->enemy) && told->enemy->mana.value >= RULE_CASTER && told->enemy->health.value >= RULE_LAST;
}

/* Mana Burn (0xcb5830), at one in range. */
static bool rule_burn(aiNotice_t const *told) {
    return told->enemy->mana.value >= (rule_hero(told->enemy) ? RULE_BURN_HERO : rule_data(told, 1)) && rule_within(told, 0.0f);
}

/* Siphon Mana and Life Drain (0xbba880): nothing of what they take may be lost. */
static bool rule_drain(aiNotice_t const *told) {
    edict_t const *own = told->caster, *foe = told->enemy;
    float const seconds = S_SpellDuration(told->code, told->level, false), life = seconds * rule_data(told, 1), mana = seconds * rule_data(told, 2);
    if (life > 0.0f) return foe->health.value >= life * 0.5f && (foe->health.value <= life || own->health.max_value - own->health.value >= life);
    return mana > 0.0f && own->mana.max_value - own->mana.value >= mana && foe->mana.value >= mana;
}

/* Doom (0xbba780). */
static bool rule_doom(aiNotice_t const *told) {
    if (rule_pressed(told)) return true;
    if (told->enemy->health.max_value < RULE_DOOM_LIFE || told->enemy->health.value > RULE_DOOM_SECONDS * rule_data(told, 1)) return false;
    return S_AICrowd(told->caster, &told->caster->s.origin2, RULE_DOOM_RADIUS, false).ground >= RULE_CROWD;
}

/* A Hero whom the whole `harm` of a slow spell reaches. */
static bool rule_poison(aiNotice_t const *told, float harm) {
    float const life = told->enemy->health.value;
    return G_UnitIsHero(told->enemy) && life >= harm && life <= harm + RULE_POISON_MOST && rule_within(told, RULE_POISON_REACH);
}

/* The damage of `each` every `beat` seconds while the spell lasts. */
static float rule_harm(aiNotice_t const *told, float beat, float each) {
    return beat > 0.0f ? floorf(S_SpellDuration(told->code, told->level, G_UnitIsHero(told->enemy)) / beat) * each : 0.0f;
}

/* Acid Bomb and Soul Burn (0xbba130, 0xbbafa0). */
static bool rule_acid(aiNotice_t const *told) { return rule_poison(told, rule_harm(told, rule_data(told, 6), rule_data(told, 4))); }
static bool rule_soul(aiNotice_t const *told) { return rule_poison(told, rule_harm(told, rule_data(told, 2), rule_data(told, 1))); }

/* Shadow Strike (0xcb5a40): others only when they will soon be dead. */
static bool rule_shadow(aiNotice_t const *told) {
    float const beat = S_SpellNumber(told->code, ABILITY_NUMBER_CAST, told->level), life = told->enemy->health.value;
    float const harm = rule_data(told, 5) + rule_harm(told, beat, rule_data(told, 1));
    if (G_UnitIsHero(told->enemy)) return rule_poison(told, harm);
    return life >= harm + RULE_SHADOW_LEAST && life <= harm + RULE_SHADOW_MOST && rule_within(told, 2.0f * RULE_POISON_REACH);
}

/* Charm and Transmute (0xbba450, 0xbbb3a0). Militia turns back into a Peasant. */
static bool rule_have(aiNotice_t const *told, float life) {
    if (G_UnitBuff(told->enemy, MAKEFOURCC('B','m','i','l'))) return false;
    return rule_pressed(told) || told->enemy->health.value >= life;
}
static bool rule_charm(aiNotice_t const *told) { return rule_have(told, RULE_CHARM); }
static bool rule_transmute(aiNotice_t const *told) { return rule_have(told, RULE_GOLD); }

/* Control Magic and Devour (0xcae050, 0xcb2340): whom their target lists take. */
static bool rule_any(aiNotice_t const *told) { return (void)told, true; }

/* War Club (0xcb56b0): neither for one in light armor nor for a Hero. S_WarClubTree finds the tree. */
static bool rule_club(aiNotice_t const *told) {
    uint32_t const armor = told->enemy->unit_state->defense_type;
    return armor != RULE_ARMOR_SMALL && armor != RULE_ARMOR_HERO;
}

/* ---- at a crowd round the enemy ---- */

/* Chain Lightning (0xcb2170): as many as it jumps to, a Hero alone. */
static bool rule_chain(aiNotice_t const *told) {
    uint32_t const jumps = (uint32_t)MAX(0.0f, rule_data(told, 2)), most = told->level > 1 ? RULE_CROWD + 1 : RULE_CROWD;
    uint32_t const need = rule_hero(told->enemy) || rule_pressed(told) ? 1 : MIN(jumps, most);
    return told->enemy->health.value >= rule_data(told, 1) && rule_round(told, told->enemy).enemies >= need;
}

/* Forked Lightning (0xbbab60). */
static bool rule_fork(aiNotice_t const *told) {
    forkCast_t const cast = { .caster = told->caster, .target = told->enemy, .code = told->code, .level = told->level };
    edict_t *hits[FORK_MAX_TARGETS];
    uint32_t const need = rule_hero(told->enemy) || rule_pressed(told) ? 1 : (uint32_t)MAX(0.0f, rule_data(told, 2));
    return told->enemy->health.value >= rule_data(told, 1) && S_ForkedLightningHits(&cast, hits) >= need;
}

/* Frost Nova (0xcb0c20). */
static bool rule_nova(aiNotice_t const *told) {
    if (rule_hero(told->enemy)) return true;
    if (told->enemy->health.value < rule_data(told, 1)) return false;
    aiCrowd_t const crowd = rule_round(told, told->enemy);
    return crowd.armed >= crowd.buildings + (rule_pressed(told) ? 1u : RULE_CROWD);
}

/* Shockwave, Impale and Cluster Rockets (0xcb0d40, 0xbba640). */
static bool rule_wave(aiNotice_t const *told) {
    return rule_round(told, told->enemy).ground >= (rule_pressed(told) ? RULE_CROWD - 1u : RULE_CROWD);
}

/* Carrion Swarm and Breath of Fire: along their way. Both widen as Forked Lightning does. */
static bool rule_swarm(aiNotice_t const *told) {
    forkCast_t const cast = { .caster = told->caster, .target = told->enemy, .code = told->code, .level = told->level };
    edict_t *hits[FORK_MAX_TARGETS];
    return S_ForkedLightningHits(&cast, hits) >= (rule_pressed(told) ? RULE_CROWD - 1u : RULE_CROWD);
}

/* Flame Strike (0xcae080), Blizzard and Rain of Fire (0xcadd60): on enemies who stay, twice as many as friends. */
static bool rule_fire(aiNotice_t const *told) {
    aiCrowd_t const crowd = rule_round(told, told->enemy);
    return crowd.enemies >= crowd.moving + RULE_STAY && 2 * crowd.friends <= crowd.enemies;
}

/* Inferno and its stone (0xbb9410): enough must still be there when it lands. */
static bool rule_inferno(aiNotice_t const *told) {
    float const area = S_SpellNumber(told->code, ABILITY_NUMBER_AREA, told->level);
    aiCrowd_t const crowd = S_AICrowd(told->caster, &told->enemy->s.origin2, area, true);
    return crowd.ground >= crowd.moving + RULE_STAY;
}

/* Monsoon (0xbbae50). */
static bool rule_monsoon(aiNotice_t const *told) {
    aiCrowd_t const crowd = rule_round(told, told->enemy);
    return crowd.enemies >= crowd.moving + RULE_STARS;
}

/* Death and Decay (0xcb0280): a tower. */
static bool rule_decay(aiNotice_t const *told) { return G_UnitIsStructure(told->enemy) && unit_has_attack(told->enemy); }

/* Cloud and the Horn of the Clouds (0xbba580): blinds a tower that shoots. */
static bool rule_fog(aiNotice_t const *told) {
    edict_t *tower = told->enemy;
    if (!rule_decay(told) || S_AttackProfileIsMelee(S_AttackWeapon(tower, told->mate))) return false;
    return S_AICrowd(told->caster, &told->caster->s.origin2, RULE_FIGHT_RADIUS, true).friends >= RULE_FOG_FRIENDS;
}

/* ---- round the caster ---- */

/* War Stomp and Thunder Clap (0xcad590). A caster in need would take two (0xcad130), but the spell rests for half a second
 * after this count, which comes first: with 300 life neither went off beside two Footmen (ai-spell-crowds.j). */
static bool rule_stomp(aiNotice_t const *told) {
    aiCrowd_t const crowd = rule_round(told, told->caster);
    return crowd.ground >= crowd.buildings + RULE_CROWD && crowd.friends + crowd.buildings < crowd.armed;
}

/* Howl of Terror (0xbbad10). */
static bool rule_howl(aiNotice_t const *told) {
    if (rule_pressed(told)) return true;
    aiCrowd_t const crowd = rule_round(told, told->caster);
    return crowd.ground >= crowd.buildings + RULE_CROWD;
}

/* Fan of Knives (0xcb53d0): also for one Hero it kills. */
static bool rule_knives(aiNotice_t const *told) {
    float const area = S_SpellNumber(told->code, ABILITY_NUMBER_AREA, told->level);
    if (rule_hero(told->enemy) && told->enemy->health.value <= rule_data(told, 1) && S_SpellInArea(told->enemy, &told->caster->s.origin2, area)) return true;
    return rule_round(told, told->caster).enemies >= (rule_pressed(told) ? 1u : RULE_CROWD);
}

/* Locust Swarm (0xcb0e30). */
static bool rule_locusts(aiNotice_t const *told) {
    return rule_round(told, told->caster).armed >= (told->caster->health.value <= RULE_PRESSED ? 2u : RULE_SWARM);
}

/* Starfall and Stampede (0xcb5d50, 0xbbb190). */
static bool rule_stars(aiNotice_t const *told) { return rule_round(told, told->caster).enemies >= RULE_STARS; }

/* Taunt (0xbbb2e0): draws the enemies of a friend. */
static bool rule_taunt(aiNotice_t const *told) {
    return !rule_own(told) && !G_UnitIsStructure(told->enemy) && told->caster->health.value >= RULE_TAUNT && rule_round(told, told->caster).enemies;
}

/* Roar (0xcb59a0): one time in ten, for a group. */
static bool rule_roar(aiNotice_t const *told) {
    return told->enemy->health.value >= RULE_ROAR_LIFE && (float)G_Rand() / (float)G_RAND_MAX <= RULE_ROAR_CHANCE &&
        rule_round(told, told->caster).friends >= RULE_CROWD;
}

/* ---- for the caster ---- */

static float rule_life(edict_t const *unit) { return unit->health.max_value > 0.0f ? unit->health.value / unit->health.max_value : 1.0f; }

/* Avatar (0xcacf00), in a fight of its own. */
static bool rule_avatar(aiNotice_t const *told) {
    return rule_life(told->caster) <= RULE_HALF && S_UnitAttackTarget(told->caster) && S_AttackCanTarget(told->caster, told->enemy);
}

/* Metamorphosis (0xcb3250). Bear Form and the other changes of form share the procedure and wait for their turns. */
static bool rule_demon(aiNotice_t const *told) {
    return G_AbilityCode(told->code) == MAKEFOURCC('A','E','m','e') && rule_life(told->caster) < RULE_HALF;
}

/* Divine Shield (0xcad000): the first blow. */
static bool rule_shield(aiNotice_t const *told) { return told->blow && !S_UnitInvulnerable(told->caster); }

/* Mirror Image (0xcb1630): at full mana or in need, else against a crowd round the enemy while no image is left. */
static bool rule_images(aiNotice_t const *told) {
    edict_t *own = told->caster;
    if (own->mana.value >= own->mana.max_value || rule_life(own) <= RULE_HALF) return true;
    return !S_AISummonOut(own, told->code, told->level) &&
        S_AICrowd(own, &told->enemy->s.origin2, RULE_FIGHT_RADIUS, true).armed >= RULE_CROWD;
}

/* Wind Walk (0xcb1780): to get away, if the enemy does not see through it. */
static bool rule_walk(aiNotice_t const *told) {
    edict_t const *own = told->caster;
    return (rule_life(own) < RULE_FLEE_SHARE || own->health.value < RULE_FLEE_LIFE) && !S_UnitIsDetectedByPlayer(own, told->enemy->s.player);
}

/* Bladestorm (0xcb2d10). In 1.29.2 it is the caster in need who wants the greater crowd. */
static bool rule_storm(aiNotice_t const *told) {
    edict_t *own = told->caster;
    unitAttack_t const *weapon = rule_weapon(own);
    uint32_t const need = own->health.value > RULE_PRESSED ? 1 : RULE_CROWD + 1;
    return weapon && S_AICrowd(own, &own->s.origin2, weapon->range, true).ground >= need;
}

/* The Water Elemental, the Lava Spawn and the Beastmaster's animals (0xcaea50): when more are about or the caster is in need.
 * Each has a rule of its own for any hit too (0xcad150), but its rest after this count comes before that as well: one
 * Footman who struck a healthy Archmage never met an Elemental (ai-spell-crowds.j). */
static bool rule_summon(aiNotice_t const *told) {
    return rule_life(told->caster) <= RULE_HALF ||
        S_AICrowd(told->caster, &told->mate->s.origin2, RULE_FIGHT_RADIUS, true).enemies >= RULE_CROWD;
}

/* The Phoenix (0xcae870): one at a time. */
static bool rule_phoenix(aiNotice_t const *told) { return !S_AISummonOut(told->caster, told->code, told->level); }

/* Feral Spirit (0xcb1720, 0xcb2920): the wolves cannot reach a flyer. */
static bool rule_wolves(aiNotice_t const *told) {
    if (told->hit) return G_UnitTargetType(told->enemy) != TARG_AIR;
    aiCrowd_t const crowd = S_AICrowd(told->caster, &told->mate->s.origin2, RULE_FIGHT_RADIUS, true);
    return crowd.ground >= RULE_STAY && crowd.friends <= crowd.enemies;
}

#define ASK_TOLD AI_ASK_TOLD
#define ASK_BOTH (AI_ASK_TOLD | AI_ASK_CAME)
#define ASK_ALL (AI_ASK_TOLD | AI_ASK_CREEPS)
#define ASK_HIT (AI_ASK_HIT | AI_ASK_CREEPS)

/* Left out: Finger of Death, Aerial Shackles, Earthquake, Volcano, the heals and the other support of friends keep the turns
 * of s_ai_cast.c. */
static aiSpellRow_t const ai_spells[] = {
    { CAbilityThunderBolt, rule_bolt, ASK_ALL },
    { CAbilityStormBoltCampaign, rule_bolt, ASK_ALL },
    { CAbilityFireBolt, rule_bolt, ASK_ALL },
    { CAbilityHex, rule_strong, ASK_BOTH, 50.0f },
    { CAbilityBanish, rule_strong, ASK_TOLD },
    { CAbilityPolymorph, rule_polymorph, ASK_BOTH, 50.0f },
    { CAbilityCyclone, rule_wind, ASK_BOTH, 100.0f },
    { CAbilityCripple, rule_cripple, ASK_TOLD },
    { CAbilityEnsnare, rule_net, ASK_BOTH | AI_ASK_CREEPS, 200.0f },
    { CAbilityEntanglingRoots, rule_roots, ASK_ALL },
    { CAbilitySleep, rule_sleep, ASK_ALL },
    { CAbilityPurge, rule_purge, ASK_TOLD },
    { CAbilityDrunkenHaze, rule_mute, ASK_BOTH, 50.0f },
    { CAbilityDrunkenHazeCampaign, rule_mute, ASK_BOTH, 50.0f },
    { CAbilitySilence, rule_mute, ASK_BOTH, 50.0f },
    { CAbilityManaBurn, rule_burn, ASK_TOLD | AI_ASK_SCAN },
    { CAbilityDrain, rule_drain, ASK_ALL },
    { CAbilityDrainNeutral, rule_drain, ASK_ALL },
    { CAbilityDoom, rule_doom, ASK_TOLD },
    { CAbilityAcidBomb, rule_acid, ASK_ALL },
    { CAbilitySoulBurn, rule_soul, ASK_ALL },
    { CAbilityShadowStrike, rule_shadow, ASK_ALL },
    { CAbilityCharm, rule_charm, ASK_ALL },
    { CAbilityTransmute, rule_transmute, ASK_ALL },
    { CAbilityControlMagic, rule_any, ASK_ALL },
    { CAbilityDevour, rule_any, ASK_TOLD },
    { CAbilityGrabTree, rule_club, ASK_ALL },
    { CAbilityChainLightning, rule_chain, ASK_ALL },
    { CAbilityForkedLightning, rule_fork, ASK_ALL },
    { CAbilityFrostNova, rule_nova, ASK_ALL },
    { CAbilityShockwave, rule_wave, ASK_ALL },
    { CAbilityShockwaveCairne, rule_wave, ASK_ALL },
    { CAbilityShockwaveCampaign, rule_wave, ASK_ALL },
    { CAbilityImpale, rule_wave, ASK_ALL },
    { CAbilityClusterRockets, rule_wave, ASK_ALL },
    { CAbilityCarrionSwarm, rule_swarm, ASK_ALL },
    { CAbilityBreathOfFire, rule_swarm, ASK_ALL },
    { CAbilityBreathOfFireCampaign, rule_swarm, ASK_ALL },
    { CAbilityFlameStrike, rule_fire, ASK_ALL },
    { CAbilityFlameStrikeNeutral, rule_fire, ASK_ALL },
    { CAbilityBlizzard, rule_fire, AI_ASK_CAME | AI_ASK_CREEPS },
    { CAbilityRainOfFire, rule_fire, AI_ASK_CAME | AI_ASK_CREEPS },
    { CAbilityInferno, rule_inferno, ASK_BOTH },
    { CAbilityDreadLordInferno, rule_inferno, ASK_BOTH },
    { CAbilityMonsoon, rule_monsoon, ASK_TOLD },
    { CAbilityDeathAndDecay, rule_decay, AI_ASK_CAME },
    { CAbilityCloudOfFog, rule_fog, ASK_BOTH, 50.0f },
    { CAbilityStomp, rule_stomp, ASK_ALL },
    { CAbilityWarStompCampaign, rule_stomp, ASK_ALL },
    { CAbilityThunderClap, rule_stomp, ASK_ALL },
    { CAbilityHowlOfTerror, rule_howl, ASK_TOLD },
    { CAbilityFanOfKnives, rule_knives, ASK_ALL },
    { CAbilityLocustSwarm, rule_locusts, ASK_TOLD },
    { CAbilityStarfall, rule_stars, ASK_TOLD },
    { CAbilityStampede, rule_stars, ASK_TOLD },
    { CAbilityTaunt, rule_taunt, ASK_ALL },
    { CAbilityRoar, rule_roar, ASK_ALL },
    { CAbilityAvatar, rule_avatar, ASK_HIT },
    { CAbilityMetamorphosis, rule_demon, ASK_HIT },
    { CAbilityDivineShield, rule_shield, ASK_HIT },
    { CAbilityMirrorImage, rule_images, ASK_HIT },
    { CAbilityWindWalk, rule_walk, ASK_HIT },
    { CAbilityWhirlwind, rule_storm, ASK_HIT },
    { CAbilityWaterElemental, rule_summon, ASK_ALL },
    { CAbilitySummonGrizzly, rule_summon, ASK_ALL },
    { CAbilitySummonQuillbeast, rule_summon, ASK_ALL },
    { CAbilitySummonQuilbeastCampaign, rule_summon, ASK_ALL },
    { CAbilitySummonWarEagle, rule_summon, ASK_ALL },
    { CAbilitySummonPhoenix, rule_phoenix, ASK_ALL },
    { CAbilitySpiritWolf, rule_wolves, ASK_ALL | ASK_HIT },
    { CAbilitySpiritBeast, rule_wolves, ASK_ALL | ASK_HIT }, /* ACs8 and Arsg are Feral Spirits by their code */
    { CAbilitySummonMisha, rule_wolves, ASK_ALL | ASK_HIT },
};

aiSpellRow_t const *S_AISpellRow(abilityProc_t proc) {
    FOR_LOOP(i, sizeof(ai_spells) / sizeof(*ai_spells)) if (ai_spells[i].proc == proc) return ai_spells + i;
    return NULL;
}
