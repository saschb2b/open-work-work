/*
 * s_ai_notice.c -- when a computer's units and the creeps cast in a fight by themselves (#2267, #3255, #2345, #1247).
 *
 * 1.29.2 gives these spells no turns. It tells a unit of an enemy (0x69ba10): who strikes it, whom its captain or its camp goes
 * at, and who has struck a friend that calls for help in its hearing. The unit asks its spells, the one it got last first, and
 * orders the first whose rule (s_ai_spell_rules.c) finds the occasion worth it, from any distance: it walks into range. Some
 * spells wait for a hit on the caster itself, and a few look for who comes near. It takes no AI script. A computer orders one
 * spell at a target a second, all creeps together too. Ours cast between two blows of the caster's own, only in range and at
 * whomever it was attacking, so a creep's Raider let a Hero run and a computer's Shaman hexed every Footman
 * (docs/games/warcraft-3/ai-spell-rules.md).
 */
#include "ai/bot_notice.h"
#include "ai/bot_units.h"
#include "skills/s_ai_cast.h"
#include "skills/s_ai_spell_rules.h"
#include "skills/s_skills.h"

#define NOTICE_TYPES 64 // unit types remembered, a power of two; two that share a place are looked up again in turn
#define NOTICE_SCAN_MS 2000 // ms between two looks round of Mana Burn (0xcb4190)

/* Which questions the abilities of one unit type wait for. A blow asks everybody near it, and a tower defence's wave of a
 * hundred creeps has no spell among them. Kept while the ability data stays the same. */
typedef struct {
    UnitAbilities_t const *row;
    cstring_t list;
    uint32_t generation, asks;
} noticeType_t;
static noticeType_t notice_types[NOTICE_TYPES];

#define NOTICE_CODES (MAX_ABILITIES * 2 + MAX_HERO_ABILITIES) // abilities of one unit: its type's, those given to it and its skills

static aiSpellRow_t const *notice_row(uint32_t code) {
    ability_t const *spell = code ? S_SpellAbilityForCode(code) : NULL;
    return spell ? S_AISpellRow(spell->proc) : NULL;
}

static uint32_t notice_code_asks(uint32_t code) {
    aiSpellRow_t const *row = notice_row(code);
    return row ? row->asks : 0;
}

/* The unit that is looked up brings along what it was given itself, for which its whole type is then asked in vain. */
static uint32_t notice_type_asks(edict_t const *unit) {
    UnitAbilities_t const *row = unit->data.UnitAbilities;
    uint32_t codes[NOTICE_CODES];
    if (!row || !row->abilList || !*row->abilList) return 0;
    noticeType_t *type = notice_types + (((uintptr_t)row >> 4 ^ (uintptr_t)row >> 12) & (NOTICE_TYPES - 1));
    if (type->row == row && type->list == row->abilList && type->generation == G_AbilityDataGeneration()) return type->asks;
    *type = MAKE(noticeType_t, .row = row, .list = row->abilList, .generation = G_AbilityDataGeneration());
    uint32_t const count = S_EngineeringCollectUnitAbilities(unit, codes, NOTICE_CODES);
    FOR_LOOP(i, count) type->asks |= notice_code_asks(codes[i]);
    return type->asks;
}

static uint32_t notice_asks(edict_t const *unit) {
    unitState_t const *st = unit->unit_state;
    uint32_t asks = notice_type_asks(unit);
    FOR_LOOP(i, MAX_ABILITIES) asks |= notice_code_asks(st->overrides.added[i]);
    FOR_LOOP(i, MAX_HERO_ABILITIES) asks |= st->ranks[i].level ? notice_code_asks(st->ranks[i].code) : 0;
    return asks;
}

/* Whether the unit can take an order of its own now. A creep on its way back to its camp has one. */
static bool notice_free(edict_t *unit) {
    return S_SpellIsAliveTarget(unit) && !G_IsDeferredFree(unit) && !G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) &&
        !G_UnitIsSleeping(unit) && G_BotMayUse(unit) && !(unit->orders && unit->orders->creep_guard_phase == CREEP_GUARD_RETURNING);
}

static bool notice_foe(edict_t *unit, edict_t *enemy) {
    return S_SpellIsAliveTarget(enemy) && !G_IsDeferredFree(enemy) && S_SpellIsEnemy(unit, enemy);
}

/* The casts of `unit` issue their orders until notice_orders(NULL), and what it was doing in the fight goes on after them. */
static void notice_orders(edict_t *unit) {
    S_SpellIssues(unit);
    S_SpellInterrupt(unit && (S_UnitAttackTarget(unit) || S_AttackMoveWalking(unit)) ? unit : NULL);
}

/* War Club is for the nearest tree, whoever gave the occasion, and does not count among the player's orders at an enemy. */
static bool notice_order(aiNotice_t const *told, abilityitem_t const *item) {
    bool const club = item->ability->proc == CAbilityGrabTree, aims = !club && S_UnitIsComputers(told->caster);
    edict_t *unit = told->caster, *aim = club ? S_WarClubTree(unit) : told->enemy;
    spellTargetType_t const type = S_SpellTargetTypeForCode(item->ability, told->code);
    if (S_SpellIsChanneling(unit) || S_SpellOnItsWay(unit)) return false;
    if (type == SPELL_TARGET_NONE) return S_CastNoTargetSpell(unit, told->code);
    if (!aim || (aims && !G_BotMayAim(unit, aim))) return false;
    vec2_t const at = aim->s.origin2;
    bool const ground = type == SPELL_TARGET_POINT && !club;
    if (!S_IssueSpellOrder(&MAKE(spellOrder_t, .caster = unit, .code = told->code, .order = S_AbilityOrder(unit, told->code),
                                 .unit = ground ? NULL : aim, .point = ground ? &at : NULL))) return false;
    if (aims) G_BotAimed(unit, aim);
    return true;
}

/* Puts one question to one spell; true when the unit took its order. */
static bool notice_ask(aiNotice_t *told, uint32_t ask) {
    edict_t *unit = told->caster, *enemy = told->enemy;
    abilityitem_t const item = S_AbilityItem(told->code);
    aiSpellRow_t const *row = notice_row(told->code);
    if (!row || !(row->asks & ask) || (enemy->s.player >= PLAYER_NEUTRAL_AGGRESSIVE && !(row->asks & AI_ASK_CREEPS))) return false;
    bool const round = S_SpellTargetTypeForCode(item.ability, told->code) == SPELL_TARGET_NONE;
    told->level = G_UnitAbilityLevel(unit, told->code);
    return S_AICastUsable(unit, &item, told->level) && !S_AICastWasted(&item, told->level, round ? unit : enemy) &&
        row->wants(told) && notice_order(told, &item);
}

/* Asks all spells of the unit, the newest first, until it takes an order. */
static bool notice_spells(aiNotice_t *told, uint32_t ask) {
    edict_t *unit = told->caster;
    uint32_t codes[NOTICE_CODES];
    bool cast = false;
    if (!S_AICastUnit(unit) || !(notice_asks(unit) & ask) || !notice_free(unit) || !notice_foe(unit, told->enemy)) return false;
    uint32_t count = S_EngineeringCollectUnitAbilities(unit, codes, NOTICE_CODES);
    notice_orders(unit);
    while (count-- > 0 && !cast) told->code = codes[count], cast = notice_ask(told, ask);
    notice_orders(NULL);
    return cast;
}

/* `enemy` has struck `mate`, who has called the unit, or its captain or its camp goes at him and `mate` is the unit itself.
 * Whether it took an order. */
bool S_AITold(edict_t *unit, edict_t *enemy, edict_t *mate) {
    return enemy && notice_spells(&(aiNotice_t){ .caster = unit, .enemy = enemy, .mate = mate }, AI_ASK_TOLD);
}

/* `attacker` is about to hurt the unit, with a weapon if it is a `blow`. What waits for that needs no target and comes first,
 * then he is an enemy like any other (0x667910). Whether a spell keeps the unit from answering him. */
bool S_AIHit(edict_t *unit, edict_t *attacker, bool blow) {
    aiNotice_t told = { .caster = unit, .enemy = attacker, .mate = unit, .hit = true, .blow = blow };
    bool cast = attacker && notice_spells(&told, AI_ASK_HIT);
    told.hit = told.blow = false;
    cast |= attacker && notice_spells(&told, AI_ASK_TOLD);
    return cast && (S_SpellOnItsWay(unit) || S_SpellIsChanneling(unit));
}

/* Who has come within reach of a spell that looks out for it (0xcad8c0, 0xcb3f30, 0xcb1d20). */
static bool notice_came(edict_t *unit, uint32_t code) {
    aiSpellRow_t const *row = notice_row(code);
    if (!row || !(row->asks & AI_ASK_CAME)) return false;
    botWatch_t const watch = { .unit = unit, .since = unit->spawn_time, .reach = S_SpellRange(code, G_UnitAbilityLevel(unit, code)) + row->watch };
    FILTER_BOT_UNITS(foe, foe->inuse && notice_foe(unit, foe) && G_BotFoeCame(&watch, foe))
        if (notice_ask(&(aiNotice_t){ .caster = unit, .enemy = foe, .mate = unit, .code = code, .came = true }, AI_ASK_CAME)) return true;
    return false;
}

/* Mana Burn looks round by itself (0xcb4d50): for a Hero before the others, then for who has the most to lose. */
static bool notice_scan(edict_t *unit, uint32_t code) {
    aiSpellRow_t const *row = notice_row(code);
    edict_t *best = NULL;
    if (!row || !(row->asks & AI_ASK_SCAN) || (level.time - unit->spawn_time) % NOTICE_SCAN_MS >= FRAMETIME) return false;
    float const range = S_SpellRange(code, G_UnitAbilityLevel(unit, code));
    FILTER_BOT_UNITS(foe, foe->inuse && notice_foe(unit, foe) && S_SpellTargetInRange(unit, foe, range)) {
        bool const hero = G_UnitIsHero(foe), other = best && G_UnitIsHero(best);
        if (!best || hero > other || (hero == other && foe->mana.value > best->mana.value)) best = foe;
    }
    return best && notice_ask(&(aiNotice_t){ .caster = unit, .enemy = best, .mate = unit, .code = code }, AI_ASK_SCAN);
}

/* The looks of all units that have a spell which looks out, each every half a second since it was made. One that is busy
 * misses whom it finds then. Whether one of them took an order. */
bool S_AIWatchTick(void) {
    uint32_t codes[NOTICE_CODES];
    bool any = false;
    FILTER_BOT_UNITS(unit, unit->inuse && G_BotLooks(unit->spawn_time) && S_AICastUnit(unit) && (notice_asks(unit) & (AI_ASK_CAME | AI_ASK_SCAN))) {
        G_BotWatched();
        if (!notice_free(unit)) continue;
        uint32_t count = S_EngineeringCollectUnitAbilities(unit, codes, NOTICE_CODES);
        bool cast = false;
        notice_orders(unit);
        while (count-- > 0 && !cast) cast = notice_came(unit, codes[count]) || notice_scan(unit, codes[count]);
        notice_orders(NULL);
        any |= cast;
    }
    return any;
}

/* Is the spell one of those that wait for an occasion? The turns of s_ai_cast.c leave them alone. */
bool S_AISpellWaits(abilityProc_t proc) { return S_AISpellRow(proc) != NULL; }

/* Does a creep's order of `code` hold off all other creeps' for a second (spell_ai_order_ready)? One at an enemy does. */
bool S_AISpellShares(uint32_t code) {
    aiSpellRow_t const *row = notice_row(code);
    return row && row->proc != CAbilityGrabTree && S_SpellTargetTypeForCode(S_SpellAbilityForCode(code), code) != SPELL_TARGET_NONE;
}
