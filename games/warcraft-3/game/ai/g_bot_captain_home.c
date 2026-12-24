/*
 * g_bot_captain_home.c -- where a computer and its captains are at home (#1008, #2139, #3392).
 *
 * Measured in 1.29.2 (docs/games/warcraft-3/player-ai-captain-walk.md, player-ai-unit-homing.md): no melee script calls
 * SetCaptainHome, and CreateCaptains gives each captain a home of its own. The defence captain's, where new units walk,
 * is the middle of the main hall and its Gold Mine; the attack captain's lies behind the hall as the mine sees it. Ours
 * gathered both in the way of the gold.
 */
#include "ai/bot_captain.h"
#include "ai/bot_expansion.h"
#include "ai/bot_hit.h"
#include "ai/bot_units.h"
#include "skills/s_skills.h"

#define BOT_CAPTAIN_BEHIND 300.0f // world units from the hall: (-199,-224) with the mine at (512,576), (-141,-264) with
                                  // it at (512,960), (245,172) for (-640,-448), a Tree of Life and a Great Hall alike
#define BOT_HOME_HALL 707.1f // world units, the root of 500000 (0xac19e3); a computer moves when it loses a hall so near its home

/* The captain stands at its home. A group it leads goes on to the goal it has. */
static void captain_put_home(botCaptain_t *captain) {
    captain->at = captain->home_widget;
    if (!G_BotCaptainLead(captain)) captain->goal = captain->home;
}

/* `which` is a script constant of common.ai: ATTACK_CAPTAIN 1, DEFENSE_CAPTAIN 2, BOTH_CAPTAINS 3. With its first home the
 * defence captain stands there, and whoever came into play before that is its from then on. */
static void captain_set_home(bot_t *bot, int32_t which, vec2_t const *home) {
    /* A captain takes one ground cell. Keep the requested point for AImove (#1165). */
    edict_t marker = MAKE(edict_t, .svflags = SVF_MONSTER);
    vec2_t widget;
    G_FindUnitUnstuckPosition(&marker, home, &widget);
    FOR_LOOP(i, BOT_CAPTAIN_COUNT) {
        botCaptain_t *captain = &bot->captains[i];
        bool const first = !captain->home_valid;
        if (which != 3 && which != (int32_t)i + 1) continue;
        captain->home = *home;
        captain->home_widget = widget;
        captain->home_valid = true;
        if (!first || i != BOT_CAPTAIN_DEFENSE) continue;
        captain->goal = *home;
        captain_put_home(captain);
        G_BotEnlistAll(bot);
    }
}

/* The captain stays at what it does with its group, at rest too, and comes to a new home with its next way there. Only one
 * without a group is there at once, if it is not near it already, and one whose group gives up runs there as from a lost
 * fight (1.29.2, 0xad1d00, ai-captain-new-home.j). Ours left those two where they were as well: a captain without a group
 * never was at home again. */
void G_BotSetCaptainHome(player_t *player, int32_t which, float x, float y) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    if (!bot) return;
    captain_set_home(bot, which, &MAKE(vec2_t, x, y));
    FOR_LOOP(i, BOT_CAPTAIN_COUNT) if (which == 3 || which == (int32_t)i + 1) G_BotCaptainReconsider(bot->captains + i);
}

/* The first town of an AI that starts without a hall: the Gold Mine a hall at its player's start would work, and with none in
 * reach the start itself (0xac8290). */
static bool captain_start(bot_t const *bot, vec2_t *home) {
    static edict_t *mines[MAX_ENTITIES]; /* one thread runs the game */
    int32_t const start = bot->player->start_location;
    edict_t const *best = NULL;
    if (!level.mapinfo || start < 0 || start >= MAX_PLAYERS) return false;
    botTown_t const at = { .origin = level.mapinfo->players[start].startingPosition };
    FOR_LOOP(i, S_GoldMinesFor(PLAYER_NUM(bot->player), mines))
        if ((!best || Vector2_distance(&mines[i]->s.origin2, &at.origin) < Vector2_distance(&best->s.origin2, &at.origin)) &&
            G_BotTownReaches(&at, mines[i])) best = mines[i];
    *home = best ? best->s.origin2 : at.origin;
    return true;
}

/* The homes the captains have until a script sets others, as its AI starts and again with CreateCaptains and
 * ResetCaptainLocs. Each captain stands at its own from then on (0xad1880). The computer's own home is the defence
 * captain's when CreateCaptains runs, and ResetCaptainLocs leaves it alone (0xabd160, 0xac15d0).
 * With a hall that works no mine both are at the hall (0xac822a). Ours held the nearest mine of the map for that hall's, and
 * units gathered halfway there. If that hall is younger than the captains, the first town is still the start's
 * (ai-captain-homeless.j, scene 2). */
void G_BotTownHome(bot_t *bot) {
    edict_t const *hall = G_BotMainHall(bot->player), *mine = NULL;
    vec2_t attack = { 0 };
    bool const start = captain_start(bot, &attack);
    vec2_t defence = attack;
    FOR_LOOP(i, ARRAY_COUNT(bot->towns)) if (hall && bot->towns[i].hall == hall) mine = G_BotTownMine(bot->player, i);
    float const far = mine ? Vector2_distance(&hall->s.origin2, &mine->s.origin2) : 0.0f;
    if (far > 0.0f) {
        defence = Vector2_lerp(&hall->s.origin2, &mine->s.origin2, 0.5f);
        attack = Vector2_lerp(&hall->s.origin2, &mine->s.origin2, -BOT_CAPTAIN_BEHIND / far);
    } else if (hall && (!start || !bot->threat.captains || hall->spawn_time <= bot->threat.beat)) {
        attack = defence = hall->s.origin2;
    }
    if (!hall && !start) return;
    if (!bot->home.valid) bot->home = MAKE(botHome_t, .at = defence, .valid = true);
    if (hall) {
        captain_set_home(bot, 2, &defence);
        captain_put_home(bot->captains + BOT_CAPTAIN_DEFENSE);
    }
    captain_set_home(bot, 1, &attack);
    captain_put_home(bot->captains + BOT_CAPTAIN_ATTACK);
}

/* A hall is lost. If its computer is at home there, the newest of its other halls is its home and both captains' from now
 * on, one still being built too (BZ_COMPAT_GUESS), and without another one nothing changes (0xac1960,
 * ai-captain-second-home.j). Ours stayed at the ruins: every new unit walked there. */
void G_BotHallLost(edict_t const *lost) {
    bot_t *bot = G_BotState(lost->s.player);
    edict_t const *hall = NULL;
    if (!bot || !bot->home.valid || Vector2_distance(&lost->s.origin2, &bot->home.at) > BOT_HOME_HALL ||
        !G_UnitHasClassification(lost, WC3_UNIT_TYPE_TOWNHALL)) return;
    FILTER_BOT_UNITS(unit, unit->s.player == lost->s.player && unit != lost && G_BotUnitAlive(unit) &&
                     !G_IsDeferredFree(unit) && G_UnitHasClassification(unit, WC3_UNIT_TYPE_TOWNHALL))
        if (!hall || unit->serial > hall->serial) hall = unit;
    if (!hall) return;
    bot->home.at = hall->s.origin2;
    G_BotSetCaptainHome(bot->player, 3, hall->s.origin2.x, hall->s.origin2.y);
}

/* The attack captain stands at the point from now on, on the free cell beside it. One at rest stays there, one on its
 * way walks on from it, and no unit moves (1.29.2). */
void G_BotTeleportCaptain(player_t *player, float x, float y) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    edict_t marker = MAKE(edict_t, .svflags = SVF_MONSTER);
    if (!bot || !isfinite(x) || !isfinite(y)) return;
    G_FindUnitUnstuckPosition(&marker, &MAKE(vec2_t, x, y), &bot->captains[BOT_CAPTAIN_ATTACK].at);
}

/* 1.29.2's ResetCaptainLocs forgets the script's SetCaptainHome: the captain stands at its town's home again. */
void G_BotResetCaptainLocs(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    if (bot) G_BotTownHome(bot);
}
