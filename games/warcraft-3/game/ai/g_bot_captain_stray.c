/*
 * g_bot_captain_stray.c -- how a computer's attack captain keeps its group together (#3389).
 *
 * 1.29.2, read in its code (0xaca2b0, 0xacdf80, 0xace0f0) and recorded with ai-captain-stray.j and ai-captain-regroup.j
 * (docs/games/warcraft-3/player-ai-captain-group.md): once a second the captain looks who of its group is near it. When
 * one gets lost, the whole group is called to the captain, which slows down and in a melee script goes to meet it, and
 * the group gets its order again once everybody is there. Ours sent every member on by itself, so an army that a fight, a
 * crowd or a slow unit had torn apart met its enemies in pieces.
 *
 * Nobody gives a member up. One that is walled in holds the others back only until the captain, which walks on by itself,
 * meets an enemy: then all of them go for him.
 */
#include "ai/bot_captain.h"

#define STRAY_ROUND 1000 // ms of game time between two looks at who is near the captain
#define STRAY_REACH 800.0f // world units from the captain to a member's edge; one so near is with the captain, and
#define STRAY_ROOM 25.0f // world units more for each unit of the group
#define STRAY_LOST 200.0f // world units past that; further off it is lost: of three, not one 1054 off but one 1133 off
#define STRAY_FEW 10 // units of the group for each that may be away before a lost one brings everybody back
#define STRAY_FLEES 3 // units; so large a group stops running home once it is complete, unless it is outweighed

/* The artillery always counts as near, and the captain never calls it (0xad2b70). */
static bool stray_artillery(edict_t const *unit) {
    static uint32_t const types[] = {
        MAKEFOURCC('h', 'm', 't', 'm'), /* Mortar Team */
        MAKEFOURCC('o', 'c', 'a', 't'), /* Demolisher */
        MAKEFOURCC('u', 'm', 't', 'w'), /* Meat Wagon */
        MAKEFOURCC('e', 'b', 'a', 'l'), /* Glaive Thrower */
    };
    FOR_LOOP(i, sizeof(types) / sizeof(*types)) if (unit->class_id == types[i]) return true;
    return false;
}

static botStray_t *stray_of(botCaptain_t const *captain, edict_t const *unit) {
    FOR_EACH_ARRAY(botStray_t, it, captain->strays) if (it->unit == unit) return it;
    return NULL;
}

static botStray_t *stray_add(botCaptain_t *captain, edict_t *unit, bool lost) {
    uint32_t const count = ARRAY_COUNT(captain->strays);
    botStray_t *strays = gi.MemAlloc((count + 1) * sizeof(*strays));
    if (count) memcpy(strays, captain->strays, count * sizeof(*strays));
    if (captain->strays) gi.MemFree(captain->strays);
    strays[count] = MAKE(botStray_t, .unit = unit, .lost = lost);
    captain->strays = strays;
    ARRAY_COUNT(captain->strays)++;
    return strays + count;
}

/* AddAssault's new unit counts as away until the next round, however near it stands. A CaptainAttack in the same tick
 * therefore calls the whole group, and the captain comes to it (1.29.2). Whether the captain calls it at all. */
bool G_BotCaptainAwait(botCaptain_t *captain, edict_t *unit) {
    if (stray_artillery(unit)) return false;
    stray_add(captain, unit, true);
    return true;
}

/* It is near the captain again, or no longer in its group. */
void G_BotCaptainForget(botCaptain_t *captain, edict_t const *unit) {
    botStray_t *it = stray_of(captain, unit);
    if (it) *it = captain->strays[--ARRAY_COUNT(captain->strays)];
}

bool G_BotCaptainMisses(botCaptain_t const *captain, edict_t const *unit) { return stray_of(captain, unit); }

/* How near a member of its group has to be to be with the captain. */
float G_BotCaptainReach(botCaptain_t const *captain) {
    uint32_t count = 0;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) count += G_BotUnitAlive(*member);
    return STRAY_REACH + STRAY_ROOM * count;
}

/* How many of its group the captain waits for. */
uint32_t G_BotCaptainMissing(botCaptain_t const *captain) {
    uint32_t count = 0;
    FOR_EACH_ARRAY(botStray_t const, it, captain->strays) count += G_BotUnitAlive(it->unit);
    return count;
}

/* The group's order on, for everybody if it is complete. A captain at rest goes up with them to the home it last turned to. */
static void stray_send_on(bot_t *bot) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    bool const out = captain->state == BOT_CAPTAIN_ACTIVE || captain->fresh;
    if (captain->state == BOT_CAPTAIN_IDLE) captain->state = BOT_CAPTAIN_GATHERING;
    if (out || captain->home_valid) G_BotCaptainMarch(bot, out ? BOT_CAPTAIN_ALL : BOT_CAPTAIN_FREE);
}

/* A member is near the captain again. In a fight it goes for the captain's enemy. Else the group gets its order again once
 * it is complete, and one of three or more that ran home from a fight runs no more. */
static void stray_back(bot_t *bot, edict_t *unit) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    G_BotCaptainForget(captain, unit);
    if (captain->foe) {
        G_BotCaptainOrderOne(bot, unit, &MAKE(botCaptainOrder_t, .id = G_OrderId("attack"), .to = captain->foe_at, .who = BOT_CAPTAIN_FREE));
        return;
    }
    if (G_BotCaptainMissing(captain)) return;
    if (captain->state == BOT_CAPTAIN_RETREATING && !captain->weak && G_BotCaptainGroupSize(bot->player) >= STRAY_FLEES)
        captain->state = BOT_CAPTAIN_RETURNING;
    stray_send_on(bot);
}

/* A member is not near the captain. In a fight one with no eye for the captain's enemy is called back, with "AImove" and,
 * once it is lost, with "move". Else a lost one brings everybody back, or in a large group comes back alone. */
static void stray_away(bot_t *bot, edict_t *unit, float past) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    botStray_t *it = stray_of(captain, unit);
    bool const left = !it;
    if (left) it = stray_add(captain, unit, false);
    bool const lost = past > STRAY_LOST && !it->lost;
    it->lost |= lost;
    if (captain->foe) {
        if (G_BotCaptainMemberFoe(unit) == captain->foe) return;
        if (left) G_BotCaptainRecall(captain, unit, "AImove");
        if (lost) G_BotCaptainRecall(captain, unit, "move");
    } else if (lost && G_BotCaptainMissing(captain) <= G_BotCaptainGroupSize(bot->player) / STRAY_FEW) {
        G_BotCaptainRecall(captain, unit, "move");
    } else if (lost) {
        stray_send_on(bot);
    }
}

/* The round, once a second, from where the captain stands when it begins and one member after the other. 1.29.2's called
 * two of three from 1500 off and stood beside them at once; a second later it sent all three on, the two first, though the
 * third was no longer near it by then. One that is off the map is out of its reach wherever that happened: when a script hid
 * one of four beside 1.29.2's captain it called the others at once. Ours went by the place it had left and called them 1100
 * further on. A captain that its script has sent off alone in a fight looks after nobody. */
void G_BotCaptainKeep(bot_t *bot) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    if (level.time % STRAY_ROUND >= FRAMETIME || captain->apart) return;
    vec2_t const at = captain->at;
    float const reach = G_BotCaptainReach(captain);
    for (uint32_t i = ARRAY_COUNT(captain->units); i-- > 0;) {
        edict_t *unit = captain->units[i];
        if (!G_BotUnitAlive(unit) || stray_artillery(unit)) continue;
        float const off = G_BotCaptainOffMap(unit) ? FLT_MAX : Vector2_distance(&unit->s.origin2, &at) - unit->collision;
        float const past = off - reach;
        if (past > 0) stray_away(bot, unit, past);
        else if (stray_of(captain, unit)) stray_back(bot, unit);
    }
}
