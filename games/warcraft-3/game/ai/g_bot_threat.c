/*
 * g_bot_threat.c -- a hit on a computer's town: TownThreatened, and what its captains do about it (#2908, #2954, #3391).
 *
 * Measured in 1.29.2 with tools/parity/probes/town-threatened.j, ally-defend.j and ai-home-army.j, and read in its code;
 * docs/games/warcraft-3/ai-town-threatened.md and player-ai-home-army.md have the rows and what they leave open. Whoever is
 * hit calls for help, and what of the computer's town stands near him makes the hitter the town's attacker: the captain at
 * home goes to him with everybody, the wave comes too once it is serious. Ours only remembered him for the script, and
 * before that answered true for any attack order on any owned unit anywhere, so a computer whose army fought in the field
 * built its towers and held its attacks for two thirds of a Footman Frenzy game.
 */
#include "ai/bot_captain.h"
#include "ai/bot_enemy.h"
#include "ai/bot_release.h"
#include "ai/bot_threat.h"
#include "ai/bot_units.h"
#include "skills/s_skills.h"
#include "units/call_for_help.h"

/* A Paladin was in reach 1610.4 east of the start with a Farm (collision 72) at 640, and 1072.6 from a Town Hall
 * (collision 176); out of it at 1613.1 and 1075.2: 898.4 to 899.2 past either building's collision. A Footman was in
 * reach 912 from a paused Peasant (16) and 930 from a Knight (32), and out of it at 920 and 960. */
#define BOT_TOWN_REACH 899.0f // world units from the collision edge of a unit of the town to the centre of the unit hit
#define BOT_TOWN_LOW 0.6f // of a building's life; a hit near one with less brings the wave too
#define BOT_THREAT_END 2000 // ms of game time, the even seconds an answer ends at and the captains listen again
#define BOT_THREAT_LOOK 1000 // ms between two looks at the enemy the defence captain has
#define BOT_THREAT_LOOKS 3 // looks after the last hit on the town that end the captain's interest, 3.0 s in every row measured
#define BOT_THREAT_TAKEN 6 // looks, the same for an enemy it took by itself; the first three do not count (0xacd98d)
#define BOT_THREAT_RANGE 1200.0f // world units round the town's attacker; the enemies there are weighed
#define BOT_THREAT_SERIOUS 8 // levels; more of them round him bring the wave
#define BOT_THREAT_HERO 4 // levels; a Hero counts so many, and half of his own rounded up
#define BOT_THREAT_WAVE 3 // units; a smaller group away from home is not called, nor an ally's

/* What of a town stands near the unit hit, the most serious last. */
typedef enum {
    BOT_TOWN_NONE,
    BOT_TOWN_UNIT, /* a worker, a guard at its post or a unit the AI does not lead */
    BOT_TOWN_BUILDING,
    BOT_TOWN_RUIN, /* a building under BOT_TOWN_LOW */
} botTownPart_t;

/* The town's attacker while he lives, or NULL. */
edict_t *G_BotThreatFoe(bot_t const *bot) {
    edict_t *foe = bot->threat.unit;
    return foe && foe->inuse && foe->spawn_time == bot->threat.born && !M_IsDead(foe) && !G_IsDeferredFree(foe) ? foe : NULL;
}

bool G_BotTownThreatened(player_t *player) {
    return player && PLAYER_NUM(player) < MAX_PLAYERS && G_BotThreatFoe(&level.bots[PLAYER_NUM(player)]);
}

/* The computer's army: what a captain took and, once the script called StopGathering (common.ai's InitAI does), all that
 * came into play while it ran, workers and whoever has a guard post apart. A unit older than the script and in no captain
 * is none of it. */
static bool threat_army_unit(bot_t const *bot, edict_t const *unit) {
    if (G_BotCaptainHasUnit(bot, unit)) return true;
    if (!bot->threat.leads || G_BotHoldsPost(bot, unit)) return false;
    FOR_EACH_ARRAY(botHoming_t, it, bot->homing) if (it->unit == unit && it->spawn_time == unit->spawn_time) return true;
    return false;
}

/* One that its script took away with RemoveGuardPosition is nobody's (0xac6ae0). */
static botTownPart_t threat_town_part(bot_t const *bot, edict_t const *unit) {
    if (G_UnitIsStructure(unit))
        return unit->health.value < unit->health.max_value * BOT_TOWN_LOW ? BOT_TOWN_RUIN : BOT_TOWN_BUILDING;
    bool const taken = !G_UnitIsWorker(unit) && G_BotGuardRemoved(unit);
    return taken || threat_army_unit(bot, unit) ? BOT_TOWN_NONE : BOT_TOWN_UNIT;
}

/* Of two attackers the captains go for the Hero, then for the one that tears buildings down (0xac4260). */
static uint32_t threat_rank(edict_t const *foe) {
    if (G_UnitIsHero(foe) && !(foe->aiflags & AI_ILLUSION)) return 2;
    return foe->unit_state->attack1.type == ATK_SIEGE;
}

static void threat_set(bot_t *bot, edict_t *foe) {
    bot->threat.unit = foe;
    bot->threat.born = foe->spawn_time;
    FOR_LOOP(i, BOT_CAPTAIN_COUNT) bot->captains[i].early = G_BotCaptainFoe(bot->captains + i) == foe;
}

/* Whether this enemy is nearer to the captain at home than the one the town knows. 1.29.2 changes nothing else for the same
 * one or one farther away. BZ_COMPAT_GUESS: of two of one rank it takes the shorter way on foot, ours the nearer one. */
static bool threat_nearer(bot_t const *bot, edict_t const *foe) {
    edict_t const *known = G_BotThreatFoe(bot);
    vec2_t const *at = &bot->captains[BOT_CAPTAIN_DEFENSE].at;
    return !known || Vector2_distance(&foe->s.origin2, at) < Vector2_distance(&known->s.origin2, at);
}

/* Whether the enemies round the attacker are more than the units at home are thought to deal with. */
static bool threat_serious(bot_t const *bot, edict_t const *foe) {
    int32_t levels = 0;
    FILTER_BOT_UNITS(unit, G_BotUnitAlive(unit) && G_BotIsHostile(bot->player, unit) &&
        Vector2_distance(&unit->s.origin2, &foe->s.origin2) <= BOT_THREAT_RANGE)
        levels += G_UnitIsHero(unit) ? (G_BotUnitLevel(unit) + 1) / 2 + BOT_THREAT_HERO : G_BotUnitLevel(unit);
    return levels > BOT_THREAT_SERIOUS;
}

/* A computer's wave comes to an attacker it can hit, but not one that its script has sent to die. */
static bool threat_wave_comes(bot_t const *bot, edict_t *foe, bool near) {
    botCaptain_t const *wave = bot->captains + BOT_CAPTAIN_ATTACK;
    return !wave->suicide && (near || G_BotCaptainSize(wave) >= BOT_THREAT_WAVE) && G_BotCaptainCanHit(wave, foe);
}

/* A melee script's computer in serious trouble calls its computer allies' waves as well (0xac3890). */
static void threat_call_allies(bot_t const *bot, edict_t *foe) {
    FOR_LOOP(i, MAX_PLAYERS) {
        bot_t *ally = level.bots + i;
        if (ally == bot || !ally->vm || !ally->threat.captains || !G_PlayerAnswersCall(PLAYER_NUM(bot->player), i) ||
            !G_BotIsHostile(ally->player, foe) || !threat_wave_comes(ally, foe, false) || !threat_nearer(ally, foe)) continue;
        threat_set(ally, foe);
        G_BotCaptainGoTo(ally->captains + BOT_CAPTAIN_ATTACK, &foe->s.origin2);
    }
}

/* A hit beside `part` of this computer's town (0xac3890). Every one keeps the captain at the enemy it has, but the captains
 * hear only of the first between two even seconds, and only a nearer attacker changes anything. All of them go to the one
 * who counts, who need not be the one that struck. */
static void threat_alarm(bot_t *bot, edict_t *foe, botTownPart_t part) {
    botCaptain_t *guards = bot->captains + BOT_CAPTAIN_DEFENSE, *wave = bot->captains + BOT_CAPTAIN_ATTACK;
    edict_t *known = G_BotThreatFoe(bot);
    if (guards->foe) bot->threat.hold = BOT_THREAT_LOOKS;
    if (bot->threat.told) return;
    bot->threat.told = true;
    if (!threat_nearer(bot, foe)) return;
    bool const serious = part == BOT_TOWN_RUIN || (part == BOT_TOWN_BUILDING && threat_serious(bot, foe));
    if (!known || threat_rank(foe) >= threat_rank(known)) threat_set(bot, foe);
    foe = bot->threat.unit;
    if (serious && bot->threat.melee) threat_call_allies(bot, foe);
    if (G_BotCaptainLead(guards)) G_BotCaptainGoTo(guards, &foe->s.origin2);
    if (serious && threat_wave_comes(bot, foe, !G_BotCaptainAway(wave))) G_BotCaptainGoTo(wave, &foe->s.origin2);
}

/* `target`, hit by an enemy, calls for help (G_UnitCallsForHelp). Each computer that answers its player's calls looks at
 * what of its own town stands near it, whoever's it is: a creep that hit an ally's Footman beside the computer's Farm drew
 * all of its Footmen, one beside the ally's Farm did not (#2954). Something of the town is near itself, so it counts
 * anywhere on the map, one of the army only beside the others. The collision is the authored one of the unit's own rows,
 * as for weapon reach: a building's edict holds half its pathing core, 64 for a Farm, which left out a Hero that 1.29.2
 * counts. A building of a player without a script is a town of every computer that has SetDefendPlayer too, however far
 * off (0xac6b30, #1627). The orders wait for G_RunEventsNow. */
void G_BotTownHit(edict_t *target, edict_t *attacker) {
    uint32_t const owner = target->s.player;
    uint32_t hear = 0; /* one bit for each player */
    botTownPart_t parts[MAX_PLAYERS] = { BOT_TOWN_NONE };
    FOR_LOOP(i, MAX_PLAYERS) {
        bot_t const *bot = level.bots + i;
        if (bot->vm && bot->threat.captains && (!bot->threat.told || bot->captains[BOT_CAPTAIN_DEFENSE].foe) &&
            G_PlayerAnswersCall(owner, i) && G_BotIsHostile(bot->player, attacker)) hear |= 1u << i;
    }
    if (!hear) return;
    FILTER_BOT_UNITS(unit, unit->inuse && unit->s.player < MAX_PLAYERS && (hear & (1u << unit->s.player)) &&
        (unit == target || !M_IsDead(unit)) && Vector2_distance(&unit->s.origin2, &target->s.origin2) <=
        BOT_TOWN_REACH + G_UnitRowsCollision(unit->data.UnitBalance, unit->data.UnitData)) {
        botTownPart_t const part = threat_town_part(level.bots + unit->s.player, unit);
        parts[unit->s.player] = MAX(parts[unit->s.player], part);
    }
    if (G_UnitIsStructure(target) && !level.bots[owner].vm)
        FOR_LOOP(i, MAX_PLAYERS) if ((hear & (1u << i)) && (level.bots[i].flags & BOT_DEFEND_PLAYER))
            parts[i] = MAX(parts[i], threat_town_part(level.bots + i, target));
    FOR_LOOP(i, MAX_PLAYERS) if (parts[i]) threat_alarm(level.bots + i, attacker, parts[i]);
}

/* This enemy threatens the town no more: the captain that went for him has lost him or let him go. */
void G_BotThreatOver(bot_t *bot, edict_t const *foe) { if (bot->threat.unit == foe) bot->threat.unit = NULL; }

/* The defence captain took an enemy by itself, one near it or one that hit its group. */
void G_BotArmyTook(botCaptain_t const *captain) {
    if (G_BotCaptainDefends(captain)) G_BotCaptainBot(captain)->threat.hold = BOT_THREAT_TAKEN;
}

/* The army fights the attacker itself, within its weapon's reach: an attacker 900 away held the answer once the army
 * stood at it, one still walked to at the even second did not. Fights elsewhere do not hold it. */
static bool threat_fought(bot_t const *bot, edict_t const *foe) {
    FILTER_BOT_UNITS(unit, unit->inuse && unit->s.player == PLAYER_NUM(bot->player) && unit->goalentity == foe &&
        unit->currentmove && unit->currentmove->proc == CAbilityAttack && !M_IsDead(unit) && threat_army_unit(bot, unit) &&
        S_AttackCanReachFrom(unit, &unit->s.origin2)) return true;
    return false;
}

/* Whether one of the group has just struck: his weapon still cools down. Shooters do not count (0xb21320): three Riflemen at
 * 1.29.2's home let their enemy go every six seconds and took him up again (ai-home-shots.j, scene 1). */
static bool threat_struck(botCaptain_t const *captain) {
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) {
        unitState_t const *state = (*member)->unit_state;
        uint32_t const on = G_BotUnitAlive(*member) ? S_UnitWeaponsOn(*member) : 0;
        bool const shoots = (on & 1u && state->attack1.weapon > WPN_NORMAL) || (on & 2u && state->attack2.weapon > WPN_NORMAL);
        if (on && !shoots && (int32_t)(state->attack_cooldown_end_time - level.time) > 0) return true;
    }
    return false;
}

/* An answer ends at the next even second of game time, whenever the script started, but not while the defence captain has
 * an enemy. A SetMeleeAI script's takes the town's attacker at its next look, once a second counted from CreateCaptains,
 * without a word to anybody, and lets go of him at the third look after that or after the last hit, "move" home for all.
 * With the captains made at 5.6 s, hits at 19.805, 27.102 and 34.406 s ended at 20.023, 30.625 and 37.625; with captains
 * from the start, hits at 64.906 and 69.602 at 68.016 and 70.016. A look that finds one of its group just after a blow begins
 * anew, but not one of the first three after it took an enemy by itself (0xacd987). That explains the long answers of a
 * computer without an army too: every further hit held its captain another three looks. */
void G_BotThreatTick(bot_t *bot) {
    botThreat_t *threat = &bot->threat;
    botCaptain_t *guards = bot->captains + BOT_CAPTAIN_DEFENSE;
    edict_t *foe = G_BotThreatFoe(bot);
    bool const even = level.time % BOT_THREAT_END < FRAMETIME;
    if (!threat->captains) return;
    if (even) threat->told = false;
    if (even && foe && !guards->foe && !threat_fought(bot, foe)) foe = NULL;
    if (!foe) threat->unit = NULL;
    if ((level.time - threat->beat) % BOT_THREAT_LOOK >= FRAMETIME) return;
    if (!guards->foe) {
        if (!foe || !threat->melee) return;
        G_BotCaptainSetFoe(guards, foe), guards->blow = 0, guards->turned = level.time;
        threat->hold = BOT_THREAT_LOOKS;
    } else if (--threat->hold < BOT_THREAT_LOOKS && threat_struck(guards)) {
        threat->hold = BOT_THREAT_LOOKS;
    } else if (!threat->hold) {
        G_BotCaptainLetGo(guards);
        G_BotCaptainReturn(guards, BOT_CAPTAIN_RETURNING);
    }
}
