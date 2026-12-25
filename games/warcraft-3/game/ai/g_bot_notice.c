/*
 * g_bot_notice.c -- the notices a computer's units and creeps get, and what their items and spells share about them.
 */
#include "ai/bot_items.h"
#include "ai/bot_notice.h"
#include "ai/bot_units.h"
#include "skills/s_ai_cast.h"
#include "skills/s_skills.h"
#include "units/bare_order.h"

#define BOT_WATCH_MS 500 // ms between two looks for enemies that have come near (0xba9280)
#define BOT_WATCH_STEPS (BOT_WATCH_MS / FRAMETIME) // frames from one look to the next; items and spells look on different ones

/* A computer sends one unit a second at a target, an Easy one every three; Insane, and our Hard and Master, wait for
 * nothing (0xacfa40). */
static uint16_t const bot_aim_ms[WC3_AI_DIFFICULTY_COUNT] = {
    [WC3_AI_DIFFICULTY_NEWBIE] = 3000,
    [WC3_AI_DIFFICULTY_NORMAL] = 1000,
};

/* The target of each computer's last such order and its moment. No second unit takes the same one then, on any difficulty. */
static struct { uint32_t serial, time; } bot_aimed[MAX_PLAYERS];

/* Where every unit stood in each frame since the last look, for who has come near since, and when that was. Kept only
 * while something watches. Not saved: after a load nobody counts as new for half a second. */
static struct { uint32_t serial; vec2_t at; } bot_marks[BOT_WATCH_STEPS][MAX_ENTITIES];
static uint32_t bot_marked_at[BOT_WATCH_STEPS];
static bool bot_watched;

static uint32_t notice_step(void) { return level.time / FRAMETIME % BOT_WATCH_STEPS; }

/* The marks go with the map: the next one gives the same serials out again. */
void G_BotNoticeReset(void) {
    memset(bot_marks, 0, sizeof(bot_marks)), memset(bot_aimed, 0, sizeof(bot_aimed));
    memset(bot_marked_at, 0, sizeof(bot_marked_at)), bot_watched = false;
}

/* An enemy has struck `mate`, who has called this unit, or its captain goes at him and `mate` is the unit itself. Its items
 * hear of it first, then its spells. Whether a spell was ordered, which then goes before all else the call has it do. */
bool G_BotTold(edict_t *unit, edict_t *enemy, edict_t *mate) {
    G_BotItemsTold(unit, enemy, mate);
    return S_UnitIsComputers(unit) && enemy && enemy->inuse && mate->inuse && S_AITold(unit, enemy, mate);
}

/* Under any order but an attack and its captain's own move a unit uses nothing by itself (0xb4a4a0). */
bool G_BotMayUse(edict_t *unit) {
    uint32_t const order = G_GetCurrentOrderId(unit);
    return !order || order == G_OrderId("attack") || order == ORDER_ID_AI_MOVE;
}

/* False while the player's last order at a target is too fresh, and for a target the unit does not see. */
bool G_BotMayAim(edict_t const *unit, edict_t const *target) {
    uint32_t const player = unit->s.player;
    if (level.time < G_BotState(player)->aim_next || !S_SpellCasterSees(unit, target)) return false;
    return bot_aimed[player].serial != target->serial || bot_aimed[player].time != level.time;
}

void G_BotAimed(edict_t const *unit, edict_t const *target) {
    uint32_t const player = unit->s.player;
    bot_aimed[player].serial = target->serial, bot_aimed[player].time = level.time;
    G_BotState(player)->aim_next = level.time + bot_aim_ms[G_GetPlayerClientByNumber(player)->jass.ai_difficulty];
}

/* Whether this is the frame for a look of something that came to its unit at `since`. */
bool G_BotLooks(uint32_t since) { return level.time > since && (level.time - since) % BOT_WATCH_MS < FRAMETIME; }

/* A look is made in this frame, so the next one needs to know who stood where. */
void G_BotWatched(void) { bot_watched = true; }

/* Whether `foe` has come within reach since the last look. The first finds all who are there. */
bool G_BotFoeCame(botWatch_t const *watch, edict_t const *foe) {
    uint32_t const step = notice_step(), was = foe->s.number, own = watch->unit->s.number;
    if (!S_SpellInArea(foe, &watch->unit->s.origin2, watch->reach)) return false;
    if (level.time - watch->since < 2 * BOT_WATCH_MS) return true;
    if (bot_marked_at[step] + BOT_WATCH_MS != level.time) return false;
    if (bot_marks[step][was].serial != foe->serial || bot_marks[step][own].serial != watch->unit->serial) return true;
    return Vector2_distance(&bot_marks[step][was].at, &bot_marks[step][own].at) > watch->reach + MAX(0.0f, foe->collision);
}

/* The end of a frame's looks. */
void G_BotNoticeFrame(void) {
    uint32_t const step = notice_step();
    if (!bot_watched) return;
    FILTER_BOT_UNITS(unit, unit->inuse) {
        bot_marks[step][unit->s.number].serial = unit->serial;
        bot_marks[step][unit->s.number].at = unit->s.origin2;
    }
    bot_marked_at[step] = level.time, bot_watched = false;
}
