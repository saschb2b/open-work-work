/*
 * g_bot_captain_odds.c -- whether a computer's attack group is strong enough for its fight (#3390, #1621).
 *
 * 1.29.2, read in its code (0xad1e20, 0xad1d00) and recorded with ai-captain-odds.j
 * (docs/games/warcraft-3/player-ai-captain-measured.md, "Group retreat"): the captain weighs both sides twice a second.
 * What it found last counts when one of its group is hit away from home and when it has lost its enemy or one of its own.
 * Ours compared hit points at each hit, wanted 1.5 times its own against it and knew no Heroes, no allies and no idle
 * creeps: it left fights 1.29.2 goes on with and died in others that 1.29.2 leaves.
 */
#include "ai/bot_captain.h"
#include "ai/bot_enemy.h"
#include "ai/bot_units.h"

#define BOT_ODDS_RANGE 1200.0f // world units; whoever stands so near the captain is weighed (0x112d7fc)
#define BOT_ODDS_LOST 0.6f // of the enemies' units; a side whose units weigh no more is weak (0x11b4b34)
#define BOT_ODDS_SURE 1.5f // times the enemies' units; one whose units weigh more is strong whatever Heroes it meets (0x11b4b30)
#define BOT_ODDS_HERO 0.4f // share of his life; one Hero of the group above it stands up to stronger Heroes (0x11b4b14)
#define BOT_ODDS_NEUTRAL 0.9f // what a neutral player's unit weighs of any other's (0x10db0c8)
#define BOT_ODDS_GROUP 3 // fighters; a group with fewer goes home when it has lost an enemy
#define BOT_ODDS_CROWD 7 // members, casters too; so many stay for the next enemy as well

/* A unit's level, a Hero's own, times the share of his life that he has left. A building without a weapon has level 0. */
static float odds_weight(edict_t const *unit) {
    return unit->health.max_value > 0.0f ? G_BotUnitLevel(unit) * unit->health.value / unit->health.max_value : 0.0f;
}

/* Units and Heroes are summed apart. The captain's side is all the computer is at peace with, not its group alone. */
static bool odds_weak(botCaptain_t const *captain) {
    player_t *player = G_BotCaptainBot(captain)->player;
    float own = 0.0f, against = 0.0f, heroes = 0.0f;
    FILTER_BOT_UNITS(unit, G_BotUnitAlive(unit) && !(unit->aiflags & AI_ILLUSION) &&
        Vector2_distance(&unit->s.origin2, &captain->at) <= BOT_ODDS_RANGE) {
        bool const hostile = G_BotIsHostile(player, unit);
        float const weight = odds_weight(unit);
        if (G_UnitIsHero(unit)) heroes += hostile ? -weight : weight;
        else if (!hostile) own += weight;
        else against += unit->s.player >= PLAYER_NEUTRAL_AGGRESSIVE ? BOT_ODDS_NEUTRAL * weight : weight;
    }
    if (own <= BOT_ODDS_LOST * against) return true;
    if (heroes >= 0.0f || own > BOT_ODDS_SURE * against) return false;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member) && G_UnitIsHero(*member) && !((*member)->aiflags & AI_ILLUSION) &&
            (*member)->health.value > BOT_ODDS_HERO * (*member)->health.max_value) return false;
    return true;
}

/* Every half second, in a fight for the first time BOT_CAPTAIN_TURN after the captain took its enemy: until then the group
 * counts as strong, and a hit turns nobody. Once the fight is over it counts as strong again. */
void G_BotCaptainWeigh(botCaptain_t *captain) {
    uint32_t const since = level.time - captain->turned;
    if ((G_BotCaptainBot(captain)->flags & BOT_GROUPS_FLEE) && since >= BOT_CAPTAIN_TURN &&
        (since - BOT_CAPTAIN_TURN) % BOT_CAPTAIN_LOOK < FRAMETIME) captain->weak = captain->foe && odds_weak(captain);
}

/* How many of its group carry a fight (0xac9b28): for a melee script the Heroes and whoever has no mana, a summoned unit
 * too, for a campaign's script everybody. */
uint32_t G_BotCaptainFighters(botCaptain_t const *captain) {
    bool const melee = G_BotCaptainBot(captain)->threat.melee;
    uint32_t count = 0;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        count += G_BotUnitAlive(*member) && (!melee || (*member)->mana.max_value <= 0.0f ||
            (G_UnitIsHero(*member) && !((*member)->aiflags & AI_ILLUSION)));
    return count;
}

/* Whether the captain has an enemy or a target and nobody who fights or could hit either (0xad2bd0): the last Rifleman among
 * his Footmen is dead, the Gryphon Rider still there. */
static bool odds_helpless(botCaptain_t const *captain) {
    edict_t *foe = G_BotCaptainFoe(captain), *target = G_BotCaptainTarget(captain);
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member) && (G_BotCaptainMemberFoe(*member) || (foe && S_AttackCanTarget(*member, foe)) ||
            (target && S_AttackCanTarget(*member, target)))) return false;
    return foe || target;
}

/* Whether the group goes home whatever it is at, asked whenever the captain has lost an enemy or one of his own and when he
 * gets another home (0xad1d00). It does only away from home: with nobody left or nobody of use, and with SetGroupsFlee
 * when it is weak or has fewer than three fighters. Two Footmen and two Shamans went home, two and five Shamans stayed.
 * The defence captain's never leaves because it is weak: it has nowhere else to go. */
bool G_BotCaptainGivesUp(botCaptain_t const *captain) {
    if (!G_BotCaptainAway(captain)) return false;
    if (!G_BotCaptainLead(captain) || odds_helpless(captain)) return true;
    return (G_BotCaptainBot(captain)->flags & BOT_GROUPS_FLEE) && !G_BotCaptainDefends(captain) && (captain->weak ||
        (G_BotCaptainFighters(captain) < BOT_ODDS_GROUP && G_BotCaptainSize(captain) < BOT_ODDS_CROWD));
}

/* The group goes on with what it is at, or runs home as from a lost fight if it gives up. */
void G_BotCaptainReconsider(botCaptain_t *captain) {
    if (!G_BotCaptainGivesUp(captain)) return;
    G_BotCaptainReturn(captain, BOT_CAPTAIN_RETREATING);
    G_RunEventsNow();
}
