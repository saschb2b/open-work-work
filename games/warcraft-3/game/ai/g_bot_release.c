/*
 * g_bot_release.c -- whose a computer's unit is (#2139). A script takes one into its own hands with
 * RemoveGuardPosition, ShowUnit(false) or an order, and 1.29.2's passes then leave it alone
 * (docs/games/warcraft-3/player-ai-released-units.md).
 */
#include "ai/bot_release.h"
#include "skills/s_skills.h"

bool G_BotCaptainHasUnit(bot_t const *bot, edict_t const *unit) {
    FOR_LOOP(i, BOT_CAPTAIN_COUNT) FOR_EACH_ARRAY(edict_t *const, member, bot->captains[i].units)
        if (*member == unit) return true;
    return false;
}

/* What a captain, a guard post and a harvest pass may take. They took released units too, so a script lost each one to
 * the next AddAssault. */
bool G_BotUnitFree(bot_t const *bot, edict_t const *unit) {
    return !G_BotCaptainHasUnit(bot, unit) && !G_BotGuardRemoved(unit);
}

/* A unit that no harvest pass and no building request takes. In 1.29.2 a worker hidden with ShowUnit, released, or on
 * a script's Move, Patrol or Attack stays with it, and is taken once it is shown, recycled or done; Stop and Hold
 * Position are done at once. The passes took all of these: the hidden Wisps that AMAI sends out to measure its paths
 * went to the trees instead, and it never found an expansion. A Ghoul, no worker by its classification, is taken from
 * a Move or Patrol, the AI's own walk home among them, and keeps any order while hidden. A gathering order of the
 * map's own keeps none of them (#1170). */
bool G_BotWorkerBusy(edict_t const *unit) {
    abilityProc_t const proc = unit->currentmove ? unit->currentmove->proc : NULL;
    bool const worker = G_UnitIsWorker(unit), ordered = G_GetCurrentOrderId(unit) != 0;
    if (proc == CAbilityRepair || G_BotGuardRemoved(unit)) return true;
    if (G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_HIDDEN)) return worker || ordered;
    return ordered && (proc == CAbilityAttack || (worker && (proc == CAbilityMove || proc == CAbilityPatrol)));
}

/* 1.29.2's attack group of eight was four in the instant four of them were released (ai-captain-released.j). */
void G_BotLeaveCaptains(edict_t const *unit) {
    bot_t *bot = &level.bots[unit->s.player];
    FOR_LOOP(i, BOT_CAPTAIN_COUNT) {
        botCaptain_t *captain = &bot->captains[i];
        uint32_t kept = 0;
        FOR_EACH_ARRAY(edict_t *, member, captain->units) if (*member != unit) captain->units[kept++] = *member;
        ARRAY_COUNT(captain->units) = kept;
    }
}
