/*
 * g_bot_item_rules.c -- what each class of item asks before a computer's unit uses it (#1651, #1652, #1653).
 *
 * One function for each rule of 1.29.2's program, whose address stands beside it; ai-item-rules.j confirms most of them in
 * the game (docs/games/warcraft-3/ai-item-rules.md). g_bot_items.c says when a rule is asked.
 */
#include "ai/bot_enemy.h"
#include "ai/bot_hit.h"
#include "ai/bot_items.h"
#include "ai/bot_units.h"
#include "skills/s_ai_cast.h"
#include "skills/s_ai_crowd.h"
#include "skills/s_skills.h"
#include "units/area_order.h"
#include "units/bare_order.h"
#include "units/buff_filter.h"
#include "world/g_day_night.h"

/* All numbers here are 1.29.2's own, read in its program. */
#define USE_LOW_LIFE 200.0f // hit points; under it Invisibility and a Staff for a Hero, up to it a smaller wound counts
#define USE_WOUND 50.0f // hit points missing, enough up to USE_LOW_LIFE
#define USE_LAST_LIFE 100.0f // hit points; Restoration under it, Invulnerability and a Staff for a unit up to it
#define USE_CROWD 3 // units round one: enemies for a figurine or a shield, friends for the Beast, wounded for a scroll
#define USE_CROWD_RADIUS 500.0f // world units round the one in need, to a unit's edge; figurines and the fog
#define USE_BEAST_LIFE 200.0f // hit points of the enemy, from which on the Scroll of the Beast is worth reading
#define USE_WIND_LIFE 400.0f // hit points of the enemy, over which he is worth a Cyclone
#define USE_INFERNO_FOES 2 // enemies who stand still where the Infernal lands
#define USE_FOG_FRIENDS 2 // friends round the carrier who have to pass the tower
#define USE_SHELL_MANA 50.0f // mana of the Hero whose spells an Anti-magic Potion is for
#define USE_SHELL_LEVEL 2 // level he has to be above
#define USE_COMMAND_COST 350 // twice the gold and the lumber of a creature worth taking over
#define USE_NEGATION_RADIUS 700.0f // world units; the wand reaches 500, its area 200
#define USE_SUMMON_LIFE 0.6f // of the damage a dispel deals to a summoned unit, which must not be wasted on less
#define USE_SALVE_RADIUS 600.0f // world units round the carrier, farther than the salve itself reaches
#define USE_REGEN_BEAT 2000 // ms; also the wand's of Negation
#define USE_WARD_BEAT 3000 // ms
#define USE_WARD_LIFE 0.8f // of its whole life, up to which a friend is worth a Healing Ward
#define USE_ILLUSION_REACH 1000.0f // world units to an enemy Hero
#define USE_SOUL_REACH 800.0f // world units to an enemy Hero; the Soul Gem's own is 500, so its carrier walks up to him

/* The units a look round has gathered, in the order 1.29.2 meets them. Static, as the game runs on one thread. */
static areaVisit_t use_near[MAX_ENTITIES];

static bool use_neutral(edict_t const *unit) { return unit->s.player >= PLAYER_NEUTRAL_AGGRESSIVE; }
static bool use_real_hero(edict_t const *unit) { return G_UnitIsHero(unit) && !(unit->aiflags & AI_ILLUSION); }

static bool use_now(botUse_t const *use) {
    spellTarget_t const aim = { .type = SPELL_TARGET_NONE };
    return G_OrderUseItem(use->unit, use->item, &aim);
}

/* Under any order but an attack and its captain's own move a unit uses nothing, nor while the item's clock runs or its mana
 * is missing (0xb4a4a0). What waits for a hit does not ask this. */
static bool use_ready(botUse_t const *use) {
    uint32_t const order = G_GetCurrentOrderId(use->unit), group = G_ItemCooldownCode(use->item, use->code);
    if (order && order != G_OrderId("attack") && order != ORDER_ID_AI_MOVE) return false;
    return (!group || S_SpellCooldownReady(use->unit, group)) && S_SpellCanPay(use->unit, use->code, 1);
}

/* The carrier itself only where the item's list names `self`: 1.29.2's never wore its own Lightning Shield. */
static bool use_takes(botUse_t const *use, edict_t *target) {
    return S_SpellAllowsTarget(use->code, use->unit, target) &&
        (target != use->unit || S_SpellTargetHasToken(G_AbilityLevel(use->code, 1)->targs, "self", NULL));
}

/* The test most rules share: `enemy` is one, a neutral one only where `neutral` allows it, the one in need is a friend and
 * the item takes `target`, if it has one (0xbaa2b0). */
static bool use_fits(botUse_t const *use, edict_t *target, bool neutral) {
    if (!neutral && use_neutral(use->enemy)) return false;
    return S_SpellIsEnemy(use->unit, use->enemy) && !S_SpellIsEnemy(use->unit, use->mate) && use_ready(use) && (!target || use_takes(use, target));
}

/* It lacks all that one use gives back, or little life is left and the wound is no scratch (0xba9a70, 0xba9b00). */
bool G_BotUnitMisses(edict_t const *unit, float life, float mana) {
    float const wound = unit->health.max_value - unit->health.value;
    if (life > 0.0f && (wound >= life || (wound >= USE_WOUND && unit->health.value <= USE_LOW_LIFE))) return true;
    return mana > 0.0f && unit->mana.max_value - unit->mana.value >= mana;
}

static bool use_has_buffs(edict_t *unit, uint32_t side) {
    return G_CountBuffs(unit, &(buffFilter_t){ .sides = side, .auto_dispel = true }) > 0;
}

/* The living units whose edge lies within `radius` of the carrier, itself too. */
static uint32_t use_look_round(edict_t const *unit, float radius) {
    vec2_t const at = unit->s.origin2, corner = { at.x - radius, at.y - radius };
    uint32_t count = 0;
    FILTER_BOT_UNITS(ent, ent->inuse && S_SpellIsAliveTarget(ent) && S_SpellInArea(ent, &at, radius)) use_near[count++] = G_AreaVisit(ent, corner);
    qsort(use_near, count, sizeof(*use_near), G_AreaVisitOrder);
    return count;
}

/* ---- as damage comes in ---- */

/* Potions and Scrolls of Healing, for the carrier's own wounds (0xba7d00, 0xba7dc0). */
static bool use_heal(botUse_t const *use) {
    return use->unit->health.max_value - use->unit->health.value >= S_SpellData(use->code, 1, 1) && use_now(use);
}

/* Potion of Restoration (0xba7f70): the hit points decide, not what the drink gives. */
static bool use_last_life(botUse_t const *use) { return use->unit->health.value < USE_LAST_LIFE && use_now(use); }

/* Potions of Invisibility (0xba7e40). */
static bool use_hide(botUse_t const *use) {
    edict_t *unit = use->unit;
    if (!use->enemy || !S_SpellIsEnemy(unit, use->enemy) || S_UnitIsDetectedByPlayer(unit, use->enemy->s.player) ||
        S_UnitIsInvisibleToPlayer(unit, use->enemy->s.player)) return false;
    return (unit->health.value < unit->health.max_value * BOT_FLEE_HERO_FRACTION || unit->health.value < USE_LOW_LIFE) && use_now(use);
}

/* Potions of Invulnerability and Divinity (0xba7f00). */
static bool use_shelter(botUse_t const *use) {
    return use->enemy && S_SpellIsEnemy(use->unit, use->enemy) && !S_UnitInvulnerable(use->unit) &&
        use->unit->health.value <= USE_LAST_LIFE && use_now(use);
}

/* Potion and Scroll of Speed, against one it can fight who is faster (0xba8010). */
static bool use_speed(botUse_t const *use) {
    edict_t *unit = use->unit, *foe = use->enemy;
    return foe && S_SpellIsEnemy(unit, foe) && S_AttackCanTarget(unit, foe) && S_UnitCanTranslate(unit) && S_UnitCanTranslate(foe) &&
        S_UnitMoveSpeed(foe) > S_UnitMoveSpeed(unit) && use_now(use);
}

/* ---- as an enemy strikes it or a friend ---- */

static bool use_creature_hits_air(uint32_t type) {
    UnitWeapons_t const *row = type ? G_UnitWeapons(type) : NULL;
    if (!row) return false;
    return ((row->attacksEnabled & 1u) && (row->attack1.targetsAllowed & WC3_TARGET_FLAG_AIR)) ||
        ((row->attacksEnabled & 2u) && (row->attack2.targetsAllowed & WC3_TARGET_FLAG_AIR));
}

/* Figurines and the Book of the Dead (0xbaaa90): three enemies round the one in need who are no fewer than his friends. One
 * in the air counts only if a creature can reach it. Ours looked round the carrier alone. */
static bool use_figurine(botUse_t const *use) {
    if (use_neutral(use->enemy) || !S_SpellIsEnemy(use->unit, use->enemy)) return false;
    aiCrowd_t const crowd = S_AICrowd(use->unit, &use->mate->s.origin2, USE_CROWD_RADIUS, true);
    bool const air = use_creature_hits_air(S_SpellDataId(use->code, 1, 3)) || use_creature_hits_air(S_SpellDataId(use->code, 1, 4));
    return (air ? crowd.enemies : crowd.ground) >= USE_CROWD && crowd.friends <= crowd.enemies && use_now(use);
}

/* Scroll of Protection (0xbaae20): a friend's need, never the carrier's own. */
static bool use_protection(botUse_t const *use) {
    return !use_neutral(use->enemy) && S_SpellIsEnemy(use->unit, use->enemy) && use->mate != use->unit && use_now(use);
}

/* Scroll of the Beast (0xcb59a0, 0xcb5ed0): three of its side in reach, the carrier among them, who fight and lack it. */
static bool use_beast(botUse_t const *use) {
    float const area = S_SpellNumber(use->code, ABILITY_NUMBER_AREA, 1);
    abilityitem_t const item = S_AbilityItem(use->code);
    uint32_t fighters = 0;
    if (!use_fits(use, NULL, true) || use->enemy->health.value < USE_BEAST_LIFE) return false;
    FILTER_BOT_UNITS(unit, unit->inuse && S_SpellIsAliveTarget(unit) && !S_SpellIsEnemy(use->unit, unit) &&
                     S_SpellInArea(unit, &use->unit->s.origin2, area) && !S_AICastWasted(&item, 1, unit)) {
        edict_t const *foe = S_UnitAttackTarget(unit);
        fighters += foe && !use_neutral(foe);
    }
    return fighters >= USE_CROWD && use_now(use);
}

/* Anti-magic Potion (0xbaa880): against a real Hero with spells to cast. */
static bool use_shell(botUse_t const *use) {
    edict_t *foe = use->enemy;
    return use_real_hero(foe) && foe->mana.value >= USE_SHELL_MANA && G_BotUnitLevel(foe) > USE_SHELL_LEVEL && S_SpellIsEnemy(use->unit, foe) &&
        !S_SpellIsEnemy(use->unit, use->mate) && !S_UnitSpellImmune(use->unit) && use_now(use);
}

/* Moonstone (0xbaaba0): Night Elves turn day into night. */
static bool use_moonstone(botUse_t const *use) {
    return use_fits(use, NULL, false) && G_GetPlayerByNumber(use->unit->s.player)->race == kPlayerRaceNightElf && !G_IsNight() && use_now(use);
}

/* Vampiric Potion (0xbaae70): for one that is hurt and strikes with its own hands. */
static bool use_vampirism(botUse_t const *use) {
    edict_t *unit = use->unit, *prey = S_UnitAttackTarget(unit);
    if (use->mate != unit || !prey || unit->health.value >= unit->health.max_value || !use_fits(use, NULL, false)) return false;
    return S_AttackWeapon(unit, prey)->weapon == WPN_NORMAL && use_now(use);
}

/* Lightning Shield (0xcb1a40) goes on a friend in need or on the enemy, whoever has three enemies on the ground round him
 * and no friend but itself: the lightning burns them all. */
static bool use_lightning_on(botUse_t const *use, edict_t *bearer) {
    abilityitem_t const item = S_AbilityItem(use->code);
    if (!use_fits(use, bearer, false) || S_AICastWasted(&item, 1, bearer)) return false;
    aiCrowd_t const crowd = S_AICrowd(use->unit, &bearer->s.origin2, S_SpellNumber(use->code, ABILITY_NUMBER_AREA, 1), false);
    uint32_t const foes = use->unit->health.value < USE_LAST_LIFE ? USE_CROWD - 1 : USE_CROWD;
    return crowd.ground >= foes && crowd.friends <= (S_SpellIsEnemy(use->unit, bearer) ? 0u : 1u) && G_BotUseAt(use, bearer);
}

static bool use_lightning(botUse_t const *use) { return use_lightning_on(use, use->mate) || use_lightning_on(use, use->enemy); }

/* Wand of the Wind (0xcb51e0), also at one who comes near. */
static bool use_wind(botUse_t const *use) {
    return use_fits(use, use->enemy, false) && !use_real_hero(use->enemy) && use->enemy->health.value > USE_WIND_LIFE && G_BotUseAt(use, use->enemy);
}

/* Inferno Stone (0xbb9410), also at one who comes near: two at least must still be there when it lands. */
static bool use_inferno(botUse_t const *use) {
    if (!use_fits(use, NULL, false)) return false;
    aiCrowd_t const crowd = S_AICrowd(use->unit, &use->enemy->s.origin2, S_SpellNumber(use->code, ABILITY_NUMBER_AREA, 1), true);
    return crowd.ground >= crowd.moving + USE_INFERNO_FOES && G_BotUseAt(use, use->enemy);
}

/* Horn of the Clouds (0xbba580): blinds a tower that shoots. */
static bool use_fog(botUse_t const *use) {
    edict_t *tower = use->enemy;
    if (!use_fits(use, NULL, false) || !G_UnitIsStructure(tower) || !unit_has_attack(tower) ||
        S_AttackProfileIsMelee(S_AttackWeapon(tower, use->mate))) return false;
    return S_AICrowd(use->unit, &use->unit->s.origin2, USE_CROWD_RADIUS, true).friends >= USE_FOG_FRIENDS && G_BotUseAt(use, tower);
}

/* Rod of Command and its like (0xbaac70). */
static bool use_command(botUse_t const *use) {
    UnitBalance_t const *row = use->enemy->data.UnitBalance;
    return row && S_SpellIsEnemy(use->unit, use->enemy) && 2 * row->goldCost + row->lumberCost >= USE_COMMAND_COST && G_BotUseAt(use, use->enemy);
}

/* Staffs of Preservation and Sanctuary (0xbaafd0) save a Hero where the script lets Heroes flee, others where it lets groups. */
static bool use_staff(botUse_t const *use) {
    edict_t *mate = use->mate;
    uint32_t const flags = G_BotState(use->unit->s.player)->flags;
    bool const hero = G_UnitIsHero(mate), weak = hero ?
        mate->health.value < USE_LOW_LIFE || mate->health.value < mate->health.max_value * BOT_FLEE_HERO_FRACTION :
        mate->health.value <= USE_LAST_LIFE;
    return weak && (flags & (hero ? BOT_HEROES_FLEE : BOT_GROUPS_FLEE)) && use_fits(use, mate, true) && G_BotUseAt(use, mate);
}

/* Wand of Mana Stealing (0xbab130): nothing of what it takes may be lost. */
static bool use_mana_steal(botUse_t const *use) {
    float const mana = S_SpellData(use->code, 1, 1);
    return use->enemy->mana.value >= mana && use->unit->mana.max_value - use->unit->mana.value >= mana && use_fits(use, use->enemy, false) &&
        G_BotUseAt(use, use->enemy);
}

/* Wand of Neutralization (0xbbae00): takes curses off the friend, else spells and summons off the enemy. */
static bool use_neutralize(botUse_t const *use) {
    if (use_has_buffs(use->mate, WC3_STATUS_BUFF_NEGATIVE) && use_fits(use, use->mate, true)) return G_BotUseAt(use, use->mate);
    bool const summoned = S_SpellData(use->code, 1, 2) > 0.0f && S_UnitIsSummoned(use->enemy);
    return (summoned || use_has_buffs(use->enemy, WC3_STATUS_BUFF_POSITIVE)) && use_fits(use, use->enemy, false) && G_BotUseAt(use, use->enemy);
}

/* ---- regeneration ---- */

/* One regeneration at a time, whatever item it came from. */
static bool use_regenerates(edict_t const *unit) {
    FOR_LOOP(i, unit->unit_state ? MAX_UNIT_STATUSES : 0) {
        heroabilitystatus_t const *status = unit->unit_state->statuses + i;
        if (status->level && status->source_ability && G_AbilityCode(status->source_ability) == MAKEFOURCC('A','I','r','g')) return true;
    }
    return false;
}

/* Salves, Clarity Potions and Scrolls of Regeneration for one unit (0xba8d00). DataD: the item asks for no target, so it is
 * for its carrier. DataE: a hit ends it, so one who fights gets no salve; an enemy near keeps nobody from it. */
static bool use_regeneration_on(botUse_t const *use, edict_t *unit) {
    bool const own = S_SpellData(use->code, 1, 4) != 0.0f;
    if (!use_ready(use) || use_regenerates(unit) || (own && unit != use->unit) ||
        !G_BotUnitMisses(unit, S_SpellData(use->code, 1, 1), S_SpellData(use->code, 1, 2))) return false;
    if (own) return use_now(use);
    if (!S_SharesSpells(use->unit, unit) || !use_takes(use, unit)) return false;
    return (S_SpellData(use->code, 1, 5) == 0.0f || !S_UnitAttackTarget(unit)) && G_BotUseAt(use, unit);
}

static bool use_regeneration_told(botUse_t const *use) { return use_regeneration_on(use, use->mate); }

/* 0xbaa560: a scroll is read for three who need it, whoever they are; a salve goes to its carrier or the first friend met. */
static bool use_regeneration(botUse_t const *use) {
    float const life = S_SpellData(use->code, 1, 1), mana = S_SpellData(use->code, 1, 2);
    float const area = S_SpellNumber(use->code, ABILITY_NUMBER_AREA, 1);
    bool const own = S_SpellData(use->code, 1, 4) != 0.0f;
    uint32_t hurt = 0;
    if (own && area > 0.0f) {
        if (!use_ready(use)) return false;
        FILTER_BOT_UNITS(unit, unit->inuse && S_SpellIsAliveTarget(unit) && !(unit->aiflags & AI_ILLUSION) &&
                         S_SpellInArea(unit, &use->unit->s.origin2, area) && G_BotUnitMisses(unit, life, mana) &&
                         S_SpellAllowsAreaTarget(use->code, use->unit, unit)) hurt++;
        return hurt >= USE_CROWD && use_now(use);
    }
    if (use_regeneration_on(use, use->unit)) return true;
    uint32_t const count = own ? 0 : use_look_round(use->unit, USE_SALVE_RADIUS);
    FOR_LOOP(i, count) if (use_near[i].unit != use->unit && use_regeneration_on(use, use_near[i].unit)) return true;
    return false;
}

/* ---- looks round ---- */

/* Whom Negation is worth: a summoned enemy it hurts, an enemy with spells on him, a friend with curses. One who has both
 * kinds is left alone, as the wand takes them all. */
static bool use_negation_wants(botUse_t const *use, edict_t *unit) {
    bool const good = use_has_buffs(unit, WC3_STATUS_BUFF_POSITIVE), bad = use_has_buffs(unit, WC3_STATUS_BUFF_NEGATIVE);
    if (!S_SpellIsEnemy(use->unit, unit)) return bad && !good && S_SharesSpells(use->unit, unit);
    if (S_UnitIsSummoned(unit)) return unit->health.value >= USE_SUMMON_LIFE * S_SpellData(use->code, 1, 2);
    return good && !bad && !use_neutral(unit);
}

static bool use_negation(botUse_t const *use) {
    uint32_t const count = use_ready(use) ? use_look_round(use->unit, USE_NEGATION_RADIUS) : 0;
    FOR_LOOP(i, count) {
        edict_t *unit = use_near[i].unit;
        if (S_SpellAllowsAreaTarget(use->code, use->unit, unit) && use_negation_wants(use, unit)) return G_BotUseAt(use, unit);
    }
    return false;
}

/* 1.29.2 asks for the ward's own buff. TODO: a Paladin of its placed wards at 18 s and 33 s while its buff still ran out of the
 * last one's reach (hwd1.j, #580); a live ward of the player in reach and a buff that still runs both count here. */
static bool use_ward_heals(edict_t *unit) {
    uint32_t alias, lvl;
    edict_t *ward;
    for (uint32_t i = 0; (ward = S_RegenAuraSource(i, false, &alias, &lvl)); i++) {
        abilityitem_t const from = S_AbilityItem(ward->summon_ability);
        if (alias && ward->s.player == unit->s.player && from.ability && from.ability->proc == CAbilityHealingWard &&
            S_RegenAuraReaches(ward, unit, G_AbilityLevel(alias, lvl))) return true;
    }
    return S_RegenGridNamedRunning(unit);
}

/* Healing Wards (0xbb9dc0, 0xbb9810), where the carrier stands. The look round ends at the first friend who needs one, so an
 * enemy has to be met before him. */
static bool use_ward(botUse_t const *use) {
    spellTarget_t const aim = { .type = SPELL_TARGET_POINT, .point = use->unit->s.origin2 };
    uint32_t const count = use_ready(use) ? use_look_round(use->unit, S_SpellRange(use->code, 1)) : 0;
    bool foe = false;
    FOR_LOOP(i, count) {
        edict_t *unit = use_near[i].unit;
        if (S_SpellIsEnemy(use->unit, unit)) foe = true;
        else if (S_SharesSpells(use->unit, unit) && unit->health.value <= unit->health.max_value * USE_WARD_LIFE && !use_ward_heals(unit))
            return foe && G_OrderUseItem(use->unit, use->item, &aim);
    }
    return false;
}

/* ---- as an enemy Hero comes near ---- */

/* Wand of Illusion (0xba9280): the carrier doubles itself. */
static bool use_illusion(botUse_t const *use) { return use_real_hero(use->enemy) && !use_neutral(use->enemy) && G_BotUseAt(use, use->unit); }

/* Soul Gem (0xba9350). */
static bool use_soul(botUse_t const *use) {
    return use_real_hero(use->enemy) && S_SpellAllowsTarget(use->code, use->unit, use->enemy) && G_BotUseAt(use, use->enemy);
}

/* Town Portals and the Staff of Teleportation wait for the captain or a town in need (g_bot_teleport.c). Mana potions, the
 * Mana Stone and the Scrolls of Mana and Restoration only pay a spell that is ordered without its mana (ai_cast_pay in
 * skills/s_ai_cast.c). Dust, Gems of True Seeing and wards for sight have no rule at all: 1.29.2's never uses them. */
static botItemRule_t const bot_item_rules[] = {
    { MAKEFOURCC('A','I','h','e'), { [BOT_ASK_HIT] = use_heal } }, /* Potion of Healing, Health Stone */
    { MAKEFOURCC('A','I','h','a'), { [BOT_ASK_HIT] = use_heal } }, /* Scroll of Healing */
    { MAKEFOURCC('A','I','r','e'), { [BOT_ASK_HIT] = use_last_life } }, /* Potion of Restoration */
    { MAKEFOURCC('A','I','v','i'), { [BOT_ASK_HIT] = use_hide } }, /* Potions of Invisibility */
    { MAKEFOURCC('A','I','v','u'), { [BOT_ASK_HIT] = use_shelter } }, /* Potions of Invulnerability and Divinity */
    { MAKEFOURCC('A','I','s','a'), { [BOT_ASK_HIT] = use_speed } }, /* Scroll of Speed */
    { MAKEFOURCC('A','I','s','p'), { [BOT_ASK_HIT] = use_speed } }, /* Potion of Speed */
    { MAKEFOURCC('A','I','f','s'), { [BOT_ASK_TOLD] = use_figurine } }, /* figurines, Book of the Dead */
    { MAKEFOURCC('A','I','d','a'), { [BOT_ASK_TOLD] = use_protection } }, /* Scroll of Protection */
    { MAKEFOURCC('A','r','o','a'), { [BOT_ASK_TOLD] = use_beast } }, /* Scroll of the Beast */
    { MAKEFOURCC('A','a','m','i'), { [BOT_ASK_TOLD] = use_shell } }, /* Anti-magic Potion */
    { MAKEFOURCC('A','I','c','t'), { [BOT_ASK_TOLD] = use_moonstone } }, /* Moonstone */
    { MAKEFOURCC('A','I','p','v'), { [BOT_ASK_TOLD] = use_vampirism } }, /* Vampiric Potion */
    { MAKEFOURCC('A','l','s','h'), { [BOT_ASK_TOLD] = use_lightning } }, /* Wand of Lightning Shield */
    { MAKEFOURCC('A','c','y','c'), { [BOT_ASK_TOLD] = use_wind, [BOT_ASK_CAME] = use_wind }, .reach = 100.0f, .ranged = true }, /* Wand of the Wind */
    { MAKEFOURCC('A','U','i','n'), { [BOT_ASK_TOLD] = use_inferno, [BOT_ASK_CAME] = use_inferno }, .ranged = true }, /* Inferno Stone */
    { MAKEFOURCC('A','c','l','f'), { [BOT_ASK_TOLD] = use_fog, [BOT_ASK_CAME] = use_fog }, .reach = 50.0f, .ranged = true }, /* Horn of the Clouds */
    { MAKEFOURCC('A','I','c','o'), { [BOT_ASK_TOLD] = use_command } }, /* Item Command */
    { MAKEFOURCC('A','N','p','r'), { [BOT_ASK_TOLD] = use_staff } }, /* Staff of Preservation */
    { MAKEFOURCC('A','N','s','a'), { [BOT_ASK_TOLD] = use_staff } }, /* Staff of Sanctuary */
    { MAKEFOURCC('A','s','t','e'), { [BOT_ASK_TOLD] = use_mana_steal } }, /* Wand of Mana Stealing */
    { MAKEFOURCC('A','I','d','c'), { [BOT_ASK_TOLD] = use_neutralize } }, /* Wand of Neutralization */
    { MAKEFOURCC('A','I','r','g'), { [BOT_ASK_TOLD] = use_regeneration_told, [BOT_ASK_SCAN] = use_regeneration }, .beat = USE_REGEN_BEAT }, /* Healing Salve, Clarity Potions, Scroll of Regeneration */
    { MAKEFOURCC('A','I','d','i'), { [BOT_ASK_SCAN] = use_negation }, .beat = USE_REGEN_BEAT }, /* Wand of Negation */
    { MAKEFOURCC('A','h','w','d'), { [BOT_ASK_SCAN] = use_ward }, .beat = USE_WARD_BEAT }, /* Healing Wards */
    { MAKEFOURCC('A','I','i','l'), { [BOT_ASK_CAME] = use_illusion }, .reach = USE_ILLUSION_REACH }, /* Wand of Illusion */
    { MAKEFOURCC('A','I','s','o'), { [BOT_ASK_CAME] = use_soul }, .reach = USE_SOUL_REACH }, /* Soul Gem */
};

botItemRule_t const *G_BotItemRule(uint32_t code) {
    uint32_t const kind = G_AbilityCode(code);
    FOR_LOOP(i, sizeof(bot_item_rules) / sizeof(*bot_item_rules)) if (bot_item_rules[i].kind == kind) return bot_item_rules + i;
    return NULL;
}
