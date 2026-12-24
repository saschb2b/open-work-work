/*
 * g_bot_assault.c -- who a computer's captains lead: InitAssault, AddAssault, AddDefenders and what lets a unit go
 * again (#2139).
 *
 * 1.29.2, measured on Plunder Isle (docs/games/warcraft-3/player-ai-captain-walk.md): InitAssault forgets what the
 * script asked for and nothing else. The attack captain keeps its units, its walk and its retreat, and AddAssault
 * counts the units it leads before it takes free ones. Ours emptied the group and put the captain back in formation,
 * so every pass of a script's FormGroup lost the wave that was under way. What no wave needs is the defence captain's
 * (#3391, g_bot_home_army.c).
 */
#include "ai/bot_captain.h"
#include "ai/bot_hit.h"
#include "ai/bot_release.h"

#define BOT_INJURED_HEALTH_FRACTION 0.5f // of a unit's life; below it a wave leaves the unit at home (AI Editor's help, 0xabb029)
#define BOT_SIEGE_RANGE 600.0f // world units; RemoveSiege takes siege weapons that reach farther (0x112d82c)

/* What one of AddAssault's passes takes (captain_recruit). */
typedef struct {
    uint32_t class_id;
    int32_t qty; /* units still missing */
    bool hurt; /* the wounded as well: the second pass */
} captainWant_t;

/* CreateCaptains and the end of the script: both captains lead nobody and go nowhere. */
void G_BotClearCaptains(bot_t *bot) {
    FOR_LOOP(i, BOT_CAPTAIN_COUNT) {
        botCaptain_t *captain = &bot->captains[i];
        if (captain->units) gi.MemFree(captain->units);
        if (captain->strays) gi.MemFree(captain->strays);
        memset(captain, 0, sizeof(*captain));
    }
}

/* Let one member go. The first `claimed` stay those AddAssault counted. The captain waits for it no longer, and 1.29.2
 * tells nobody of its group about it. */
void G_BotCaptainDrop(botCaptain_t *captain, uint32_t index) {
    G_BotCaptainForget(captain, captain->units[index]);
    uint32_t const left = --ARRAY_COUNT(captain->units);
    if (index < captain->claimed) captain->claimed--;
    memmove(captain->units + index, captain->units + index + 1, (left - index) * sizeof(*captain->units));
}

/* Every frame, before anybody asks: the removed and the ones another player has now. The group outlives InitAssault,
 * and a freed edict comes back as somebody else's unit. The dead left it when they died (G_BotCaptainLost). One that has
 * gone over to another player is as much of a loss as they are (ai-captain-losses.j, scene 9). */
void G_BotCaptainPrune(bot_t *bot) {
    uint32_t const led = ARRAY_COUNT(bot->captains[BOT_CAPTAIN_ATTACK].units);
    FOR_LOOP(i, BOT_CAPTAIN_COUNT) {
        botCaptain_t *captain = &bot->captains[i];
        for (uint32_t n = ARRAY_COUNT(captain->units); n-- > 0;)
            if (!captain->units[n]->inuse || captain->units[n]->s.player != PLAYER_NUM(bot->player))
                G_BotCaptainDrop(captain, n);
    }
    if (ARRAY_COUNT(bot->captains[BOT_CAPTAIN_ATTACK].units) < led)
        G_BotCaptainReconsider(bot->captains + BOT_CAPTAIN_ATTACK);
}

uint32_t G_BotCaptainSize(botCaptain_t const *captain) {
    uint32_t count = 0;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) count += G_BotUnitAlive(*member);
    return count;
}

void G_BotCaptainAdd(botCaptain_t *captain, edict_t *unit) {
    uint32_t const count = ARRAY_COUNT(captain->units);
    edict_t **units = gi.MemAlloc((count + 1) * sizeof(*units));
    if (count) memcpy(units, captain->units, count * sizeof(*units));
    if (captain->units) gi.MemFree(captain->units);
    captain->units = units;
    captain->units[ARRAY_COUNT(captain->units)++] = unit;
}

static bool captain_unit_injured(edict_t const *unit) {
    return unit->health.max_value > 0.0f && unit->health.value < unit->health.max_value * BOT_INJURED_HEALTH_FRACTION;
}

/* A Ghoul that has gathered lumber, however little (0xabf730). */
static bool captain_unit_laden(edict_t const *unit) {
    return unit->harvest && unit->harvest->lumber > 0 && G_ActorHasSkill(unit, "Ahrl");
}

/* Whether this captain may take a unit of the type: a finished one that no captain leads and no script has taken, and for
 * the attack captain one of those at home (0xabaeb0). None on an "attack": who fights for the town is not taken for a wave. */
static bool captain_may_take(bot_t const *bot, botCaptainType_t type, edict_t *unit, uint32_t class_id) {
    if (unit->class_id != class_id || unit->s.player != bot - level.bots || !G_BotUnitAlive(unit)) return false;
    uint32_t const order = G_GetCurrentOrderId(unit);
    return !G_GetConstruction(unit) && !G_UnitHasFlag(unit, UNIT_FLAG_TRAINING) && !(unit->aiflags & AI_ILLUSION) &&
        order != G_OrderId("attack") && order != G_OrderId("attackonce") && !G_BotGuardRemoved(unit) &&
        !G_BotCaptainLeads(bot, BOT_CAPTAIN_ATTACK, unit) &&
        (type == BOT_CAPTAIN_ATTACK || !G_BotCaptainLeads(bot, BOT_CAPTAIN_DEFENSE, unit));
}

/* Persistent defender requests are totals by type: repeated AddDefenders calls reconcile
 * the same desired count instead of consuming additional units. A Ghoul with lumber stays at its work (0xabafef). */
bool G_BotAddDefenders(player_t *player, int32_t qty, uint32_t class_id) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    botCaptain_t *captain = bot ? &bot->captains[BOT_CAPTAIN_DEFENSE] : NULL;
    int32_t have = 0;
    if (!bot || qty <= 0 || !class_id) return qty <= 0;
    FOR_EACH_ARRAY(edict_t *, unit, captain->units)
        if (G_BotUnitAlive(*unit) && (*unit)->class_id == class_id) have++;
    FILTER_EDICTS(unit, have < qty && captain_may_take(bot, BOT_CAPTAIN_DEFENSE, unit, class_id) && !captain_unit_laden(unit))
        G_BotArmyBack(unit), have++;
    return have >= qty;
}

/* What the script asked for so far no longer counts. Everything else stays: 1.29.2's captain walked on to its goal, or
 * ran on home with CaptainRetreating true, and its size was the same after it. */
void G_BotInitAssault(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    botCaptain_t *captain = bot ? &bot->captains[BOT_CAPTAIN_ATTACK] : NULL;
    if (!captain) return;
    captain->claimed = captain->desired = 0;
    captain->full = true;
#ifdef WC3_DEBUG_AI
    fprintf(stderr, "WC3_DEBUG_AI assault init player=%u\n", PLAYER_NUM(player));
#endif
}

/* The member at `index` counts for the script's request. */
static void captain_claim(botCaptain_t *captain, uint32_t index) {
    edict_t *unit = captain->units[index];
    captain->units[index] = captain->units[captain->claimed];
    captain->units[captain->claimed++] = unit;
}

/* The next unit AddAssault looks at, from the newest to the oldest: 1.29.2 took the newest three of six Ghouls, from the
 * trees too. */
static edict_t *captain_next(bot_t const *bot, captainWant_t const *want, uint32_t below) {
    edict_t *best = NULL;
    FILTER_EDICTS(unit, captain_may_take(bot, BOT_CAPTAIN_ATTACK, unit, want->class_id) && unit->serial < below &&
        (want->hurt || !captain_unit_injured(unit)))
        if (!best || unit->serial > best->serial) best = unit;
    return best;
}

static void captain_enlist(botCaptain_t *captain, edict_t *unit) {
    G_BotLeaveCaptains(unit);
    G_BotCaptainAdd(captain, unit);
    captain_claim(captain, ARRAY_COUNT(captain->units) - 1);
    G_BotHomeTaken(unit);
    G_BotCaptainCall(captain, unit);
}

/* One of AddAssault's passes; how many units it took. A Ghoul that carries lumber is not among them. It brings that home first,
 * is told so by every call, and the next one after that takes it (0xabafe3, ai-wood-threat.j, scene 6). Ours came along with
 * the lumber, which the town then never got. */
static int32_t captain_recruit(bot_t *bot, captainWant_t const *want) {
    int32_t got = 0;
    uint32_t below = UINT32_MAX;
    for (edict_t *unit; got < want->qty && (unit = captain_next(bot, want, below)); below = unit->serial) {
        if (captain_unit_laden(unit)) G_BotBringLumber(unit);
        else captain_enlist(bot->captains + BOT_CAPTAIN_ATTACK, unit), got++;
    }
    return got;
}

/* The wounded come last, and with SetIgnoreInjured they only count: 1.29.2 leaves them at home and the script does not wait
 * for others in their place (0xabb029). Ours took those along again that RemoveInjuries had just sent home. Without it that
 * pass looks at everybody again, and a Ghoul with lumber is told a second time (ai-captain-wood.j, scene 1). */
static int32_t captain_add_hurt(bot_t *bot, int32_t qty, uint32_t class_id) {
    int32_t got = 0;
    if (!(bot->flags & BOT_IGNORE_INJURED)) return captain_recruit(bot, &MAKE(captainWant_t, class_id, qty, .hurt = true));
    FILTER_EDICTS(unit, got < qty && captain_may_take(bot, BOT_CAPTAIN_ATTACK, unit, class_id) && captain_unit_injured(unit)) got++;
    return got;
}

/* `qty` more units of the type for the attack captain; false when it is short of them. common.ai's FormGroup asks once
 * for each entry of its group, and two entries can name one type, so every call counts units no call since InitAssault
 * has counted: first those the captain leads already, then free ones and those at home, which it calls to it. */
bool G_BotAddAssault(player_t *player, int32_t qty, uint32_t class_id) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    botCaptain_t *captain = bot ? &bot->captains[BOT_CAPTAIN_ATTACK] : NULL;
    int32_t got = 0;
    if (!bot || qty <= 0 || !class_id) return qty <= 0;
    captain->desired += qty;
    for (uint32_t i = captain->claimed; i < ARRAY_COUNT(captain->units) && got < qty; i++)
        if (G_BotUnitAlive(captain->units[i]) && captain->units[i]->class_id == class_id) captain_claim(captain, i), got++;
    if (got < qty) got += captain_recruit(bot, &MAKE(captainWant_t, class_id, qty - got));
    if (got < qty) got += captain_add_hurt(bot, qty - got, class_id);
    captain->full &= got >= qty;
#ifdef WC3_DEBUG_AI
    fprintf(stderr, "WC3_DEBUG_AI assault add player=%u qty=%d id=%.4s ready=%d size=%u desired=%d\n",
        PLAYER_NUM(player), qty, (cstring_t)&class_id, got >= qty, G_BotCaptainGroupSize(player), captain->desired);
#endif
    return got >= qty;
}

uint32_t G_BotCaptainGroupSize(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    return bot ? G_BotCaptainSize(bot->captains + BOT_CAPTAIN_ATTACK) : 0;
}

/* Whether every AddAssault since InitAssault got its units. Later losses change nothing about it: 1.29.2 answered true
 * for a group of three with one left, and false before the first InitAssault. */
bool G_BotCaptainIsFull(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    return bot && bot->captains[BOT_CAPTAIN_ATTACK].full;
}

/* The worst wounded of a wave, or NULL: at half its life or less, no Hero, no illusion and nobody whose time is limited. */
static edict_t *captain_worst_hurt(botCaptain_t const *captain) {
    edict_t *worst = NULL;
    float least = BOT_INJURED_HEALTH_FRACTION;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) {
        edict_t *unit = *member;
        if (!G_BotUnitAlive(unit) || unit->health.max_value <= 0.0f || G_UnitIsHero(unit) || (unit->aiflags & AI_ILLUSION) ||
            unit_findstatus(unit, MAKEFOURCC('B','T','L','F'))) continue;
        float const left = unit->health.value / unit->health.max_value;
        if (left < least || (!worst && left <= least)) worst = unit, least = left;
    }
    return worst;
}

/* RemoveInjuries, before a melee script forms its next wave: 1.29.2 hands one wounded unit of the last one to the defence
 * captain, the worst, at each call (0xaccb70). Ours took all of them out at once, Heroes too, and sent them to the hall,
 * where nobody led them. That is left for a script without an army at home. TODO: a captain that has come by a Fountain of
 * Health sends all its wounded there; ours remembers none. */
void G_BotRemoveInjuries(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    botCaptain_t *captain = bot ? &bot->captains[BOT_CAPTAIN_ATTACK] : NULL;
    if (!captain) return;
    for (uint32_t i = ARRAY_COUNT(captain->units); i-- > 0;) if (!G_BotUnitAlive(captain->units[i])) G_BotCaptainDrop(captain, i);
    edict_t *unit = captain_worst_hurt(captain);
    if (!unit) return;
    edict_t const *town = G_BotMainHall(player);
    G_BotLeaveCaptains(unit);
    if (G_BotArmyLed(bot)) G_BotArmyBack(unit);
    else if (town || captain->home_valid) order_move(unit, Waypoint_addShared(town ? &town->s.origin2 : &captain->home));
}

/* Whether one of a unit's weapons is a siege engine's: it tears buildings down from far off (0xaccdd0). A Raider and a Siege
 * Engine do it from beside them and stay in the wave. */
static bool captain_unit_siege(edict_t const *unit) {
    unitAttack_t const *first = &unit->unit_state->attack1, *second = &unit->unit_state->attack2;
    return (first->type == ATK_SIEGE && first->range > BOT_SIEGE_RANGE) ||
        (second->type == ATK_SIEGE && second->range > BOT_SIEGE_RANGE);
}

/* RemoveSiege, which InitMeleeGroup calls before it asks for the next wave. The defence captain has the artillery from then
 * on, until AddAssault asks for it again. Without its army it stays where it is. */
void G_BotRemoveSiege(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    botCaptain_t *captain = bot ? &bot->captains[BOT_CAPTAIN_ATTACK] : NULL;
    if (!captain) return;
    for (uint32_t i = ARRAY_COUNT(captain->units); i-- > 0;) {
        edict_t *unit = captain->units[i];
        if (G_BotUnitAlive(unit) && !captain_unit_siege(unit)) continue;
        G_BotCaptainDrop(captain, i);
        if (G_BotUnitAlive(unit) && G_BotArmyLed(bot)) G_BotArmyBack(unit);
    }
}
