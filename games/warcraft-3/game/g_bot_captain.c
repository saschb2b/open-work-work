/*
 * g_bot_captain.c -- when a computer's attack captain turns home, and what InitAssault keeps (#1621).
 *
 * 1.29.2 measured on the Plunder Isle walkback kit (docs/games/warcraft-3/player-ai-captain-measured.md, "Group
 * retreat"): four Footmen of a SetGroupsFlee AI sent with CaptainAttack at 1 to 16 enemy Footmen. The move home went
 * to every member in the tick one of them took a hit while the enemy's life near them was over 1.5 times theirs: at
 * the first hit taken against 6, 8, 12 and 16 (never when they merely picked targets), mid-fight against 4 and 5 once
 * losses tipped the sums, never against 1 and 3. The script set the home once and called InitAssault for each wave.
 * Against 1, 3 and 4 the group was ordered home in the frame the last enemy at the goal died (#1622), though the
 * script never called CaptainGoHome.
 */
#include "g_local.h"
#include "skills/s_skills.h"

#define BOT_GROUP_FLEE_ENEMY_RADIUS 1200.0f // world units; BZ_COMPAT_GUESS: exact retail local-force comparison radius is unknown
#define BOT_GROUP_FLEE_POWER_RATIO 1.5f // enemy power over the group's; 1.29.2 turned home at 1680 vs 2520 life, fought on at 2100

/* BZ_COMPAT_GUESS: health-weighted unit level stands in for retail's battle strength. For a force of one unit type
 * it compares as the measured life sums do; mixed forces are unmeasured. */
static float G_BotRetreatUnitPower(edict_t *unit) {
    float health_fraction = 1.0f;
    float level = 1.0f;
    if (!G_BotUnitAlive(unit)) return 0.0f;
    if (unit->data.UnitBalance) level = (float)MAX(1, unit->data.UnitBalance->level);
    if (unit->health.max_value > 0.0f)
        health_fraction = MIN(1.0f, MAX(0.0f, unit->health.value / unit->health.max_value));
    return level * health_fraction;
}

/* BZ_COMPAT_GUESS: a creep counts only once it fights. 1.29.2's four Footmen fought on against five with two idle
 * Murlocs 1080 to 1320 away, inside BOT_GROUP_FLEE_ENEMY_RADIUS, that would have tipped the sums; whether retail
 * leaves out idle creeps or uses a smaller radius is unmeasured. */
static bool G_BotRetreatEnemyCombatant(edict_t *unit) {
    if (!G_BotUnitAlive(unit) || !(unit->svflags & SVF_MONSTER)) return false;
    if (unit->s.player == PLAYER_NEUTRAL_AGGRESSIVE && !unit_affectingcombat(unit)) return false;
    return (unit->unit_state->attack1.type != ATK_NONE && S_UnitAttackSlotEnabled(unit, 0)) ||
           (unit->unit_state->attack2.type != ATK_NONE && S_UnitAttackSlotEnabled(unit, 1));
}

static bool G_BotRetreatEnemyNearCaptain(botCaptain_t const *captain, edict_t *enemy) {
    FOR_EACH_ARRAY(edict_t *, member, captain->units)
        if (G_BotUnitAlive(*member) &&
            Vector2_distance(&(*member)->s.origin2, &enemy->s.origin2) <= BOT_GROUP_FLEE_ENEMY_RADIUS)
            return true;
    return false;
}

/* A live fighting unit of a player hostile to `player`, near the captain's group: what the captain weighs and fights. */
static bool G_BotCaptainEnemy(botCaptain_t const *captain, player_t *player, edict_t *enemy) {
    return enemy->s.player != PLAYER_NUM(player) && G_BotRetreatEnemyCombatant(enemy) &&
        !G_GetPlayerAlliance(player, G_GetPlayerByNumber(enemy->s.player), ALLIANCE_PASSIVE) &&
        G_BotRetreatEnemyNearCaptain(captain, enemy);
}

/* InitAssault: a new, empty assault in formation that keeps the home its script set (SetCaptainHome before it). */
void G_BotCaptainReset(botCaptain_t *captain) {
    vec2_t home = captain->home, widget = captain->home_widget;
    bool valid = captain->home_valid;
    if (captain->units) gi.MemFree(captain->units);
    if (captain->routes) gi.MemFree(captain->routes);
    *captain = MAKE(botCaptain_t, .home = home, .home_widget = widget, .home_valid = valid, .state = BOT_CAPTAIN_FORMING);
}

/* An attack hit `unit` (G_BotFleeHit, after the damage): a member of a SetGroupsFlee player's active attack captain
 * turns the whole group home when the hostile power near it outweighs the group's. */
void G_BotCaptainHit(edict_t *unit) {
    bot_t *bot = unit && unit->s.player < MAX_PLAYERS ? &level.bots[unit->s.player] : NULL;
    botCaptain_t *captain = bot ? bot->captains + BOT_CAPTAIN_ATTACK : NULL;
    player_t *player = bot ? G_GetPlayerByNumber(unit->s.player) : NULL;
    float friendly_power = 0.0f, enemy_power = 0.0f;
    bool member = false;
    if (!captain || !(bot->flags & BOT_GROUPS_FLEE) || captain->state != BOT_CAPTAIN_ACTIVE) return;
    FOR_EACH_ARRAY(edict_t *, it, captain->units)
        member |= *it == unit, friendly_power += G_BotRetreatUnitPower(*it);
    if (!member) return;
    FILTER_EDICTS(enemy, G_BotCaptainEnemy(captain, player, enemy))
        enemy_power += G_BotRetreatUnitPower(enemy);
    if (friendly_power > 0.0f && enemy_power > friendly_power * BOT_GROUP_FLEE_POWER_RATIO)
        G_BotCaptainBeginRetreat(captain);
}

/* A unit died (unit_die, its life already 0): an attack captain sent at a goal whose group had it as a hostile
 * neighbour, and has none left, walks home in this frame. Runs on every death, so a captain not on an attack goal
 * costs one look. */
void G_BotCaptainKilled(edict_t *dead) {
    if (!dead || !(dead->svflags & SVF_MONSTER)) return;
    FOR_LOOP(i, MAX_PLAYERS) {
        botCaptain_t *captain = level.bots[i].captains + BOT_CAPTAIN_ATTACK;
        player_t *player;
        bool left = false;
        if (!level.bots[i].vm || captain->state != BOT_CAPTAIN_ACTIVE || dead->s.player == i ||
            Vector2_distance(&captain->goal, &captain->home) < 1.0f)
            continue;
        player = G_GetPlayerByNumber(i);
        if (G_GetPlayerAlliance(player, G_GetPlayerByNumber(dead->s.player), ALLIANCE_PASSIVE) ||
            !G_BotRetreatEnemyNearCaptain(captain, dead))
            continue;
        FILTER_EDICTS(enemy, !left && G_BotCaptainEnemy(captain, player, enemy)) left = true;
        if (!left) G_BotCaptainGoHome(player);
    }
}
