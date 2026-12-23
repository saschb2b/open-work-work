/*
 * Stock items with a spell of their own: Wand of Mana Stealing, Amulet of Recall, Ancestral Staff and Wand of
 * Neutralization. Fix (#3063, #3064): the first three had no ability here, so a click did nothing at all; the fourth
 * dispelled the good spells of a friend too, eight units at the same moment. What they do in 1.29.2 is measured in
 * tools/parity/probes/stock-items.j, -2 and -3 and told in docs/games/warcraft-3/stock-item-spells.md.
 */
#include "s_skills.h"
#include "units/area_order.h"
#include "world/lightning.h"

#define RECALL_MAX 64 // units one Amulet of Recall brings at most, whatever a map writes in DataA (12 in the stock row)
#define NEUTRALIZE_AT_ONCE 1e6f // units per second for a row without a Missilespeed: the whole chain in its first step

/* ---- Wand of Mana Stealing (Aste) ---- */

static void mana_steal(edict_t *user, uint32_t code, edict_t *target) {
    float const mana = MIN(target->mana.value, S_SpellData(code, S_SpellLevel(user, code), 1));
    G_SpawnAbilityEffectTarget(code, WC3_EFFECT_CASTER, 0, user, NULL, true);
    G_SpawnAbilityEffectTarget(code, WC3_EFFECT_TARGET, 0, target, NULL, true);
    target->mana.value -= mana;
    user->mana.value = MIN(user->mana.max_value, user->mana.value + mana);
    G_InvalidateUnitInfoPanel(target);
    G_InvalidateUnitInfoPanel(user);
}

/* Takes DataA mana from any unit that has a mana pool, own ones too, and gives the user what fits. An empty pool is
 * taken as well: the charge goes for nothing. */
BZ_ABILITY_PROC(CAbilityItemManaSteal) {
    switch (msg) {
    case A_VALIDATE:
        if (!S_SpellIsAliveTarget(call->target->entity)) return false;
        if (call->target->entity->mana.max_value > 0) return true;
        G_ShowCommandErrorKey(call->entity, "Targetmanauser", NULL);
        return false;
    case A_EXECUTE:
        mana_steal(ent, call->item->code, call->target->entity);
        return true;
    default:
        return CAbilitySimpleSpell(ent, msg, call);
    }
}

/* ---- Amulet of Recall (AIrt) ---- */

/* One unit near the point. G_AreaVisitOrder sorts these, so the visit comes first. */
typedef struct {
    areaVisit_t visit;
    float dist; /* to the point */
} recalled_t;

/* The units of one recall in the order they are brought: the `max` nearest of the `found` ones. */
typedef struct {
    recalled_t units[RECALL_MAX];
    uint32_t count, max, found;
} recall_t;

/* The list says `nonancient`, for an Ancient on its feet; a rooted one is a building. */
static bool recall_takes(edict_t *user, uint32_t code, vec2_t const *point, edict_t *unit) {
    uint32_t const level = S_SpellLevel(user, code);
    if (unit == user || unit->targtype == TARG_WARD || G_UnitIsStructure(unit)) return false;
    if (!S_SpellAllowsAreaTarget(code, user, unit)) return false;
    if (!S_SpellInArea(unit, point, S_SpellNumber(code, ABILITY_NUMBER_AREA, level))) return false;
    return !S_SpellTargetHasToken(G_AbilityLevel(code, level)->targs, "nonancient", "nona") ||
           !G_UnitRowsHaveClassification(unit->data.UnitBalance, unit->data.UnitData, "ancient");
}

/* Keeps the nearest ones, sorted by their distance. */
static void recall_add(recall_t *recall, recalled_t unit) {
    uint32_t at = recall->count;
    recall->found++;
    if (at == recall->max && unit.dist >= recall->units[at - 1].dist) return;
    if (at == recall->max) at--;
    else recall->count++;
    for (; at && recall->units[at - 1].dist > unit.dist; at--) recall->units[at] = recall->units[at - 1];
    recall->units[at] = unit;
}

/* 1.29.2 brought fourteen Footmen in the order of their distance, the farthest two not at all, and four in the order an
 * area is gone through: it sorts them only when there are too many. */
static uint32_t recall_collect(edict_t *user, uint32_t code, vec2_t const *point, recall_t *recall) {
    uint32_t const level = S_SpellLevel(user, code);
    float const area = S_SpellNumber(code, ABILITY_NUMBER_AREA, level), most = S_SpellData(code, level, 1);
    vec2_t const corner = { point->x - area, point->y - area };
    *recall = MAKE(recall_t, .max = (uint32_t)MIN((float)RECALL_MAX, MAX(0.0f, most)));
    if (!recall->max) return 0;
    FILTER_EDICTS(unit, recall_takes(user, code, point, unit))
        recall_add(recall, (recalled_t){ G_AreaVisit(unit, corner), Vector2_distance(&unit->s.origin2, point) });
    if (recall->found == recall->count) qsort(recall->units, recall->count, sizeof(*recall->units), G_AreaVisitOrder);
    return recall->count;
}

/* Brings the user the units around a point, DataA of them at most: beside the user with DataB's clustering, else as
 * they stood around the point. A fight they were in ends; ours ran back to it. */
static void recall_bring(edict_t *user, uint32_t code, vec2_t const *point) {
    bool const cluster = S_SpellData(code, S_SpellLevel(user, code), 2) != 0.0f;
    recall_t recall;
    recall_collect(user, code, point, &recall);
    G_SpawnAbilityEffectTarget(code, WC3_EFFECT_CASTER, 0, user, NULL, true);
    FOR_LOOP(i, recall.count) {
        edict_t *unit = recall.units[i].visit.unit;
        vec2_t const away = cluster ? MAKE(vec2_t, 0, 0) : Vector2_sub(&unit->s.origin2, point);
        vec2_t const spot = Vector2_add(&user->s.origin2, &away);
        vec2_t at;
        order_stop(unit);
        G_FindUnitUnstuckPosition(unit, &spot, &at); /* keeps the spot itself when nothing near it is free */
        S_SpellRelocateUnit(unit, code, &at);
    }
}

/* 1.29.2 refuses a point with nobody to bring, and keeps the Amulet. */
BZ_ABILITY_PROC(CAbilityItemRecall) {
    recall_t recall;
    switch (msg) {
    case A_VALIDATE:
        return recall_collect(ent, call->item->code, &call->target->point, &recall);
    case A_EXECUTE:
        recall_bring(ent, call->item->code, &call->target->point);
        return true;
    default:
        return CAbilitySimpleSpell(ent, msg, call);
    }
}

/* ---- Ancestral Staff (AIsh) ---- */

/* Two Troll Berserkers for a minute, ahead of the user as Feral Spirit's wolves. DataB is their number; DataA is empty
 * in the stock row. */
static bool headhunters_call(edict_t *user, uint32_t code) {
    uint32_t const level = S_SpellLevel(user, code), unit_id = S_SpellUnitId(code, level);
    uint32_t const count = (uint32_t)MAX(0.0f, S_SpellData(code, level, 2));
    if (!unit_id || !count) return false;
    FOR_LOOP(i, count) {
        S_SummonAbilityAhead(user, code, unit_id, S_SpellDuration(code, level, false));
        G_RunEventsNow(); /* a trigger meets each one alone, as with every summon (S_SummonAbilityUnits) */
    }
    return true;
}

BZ_ABILITY_PROC(CAbilityItemHeadhunters) {
    if (msg == A_ITEM_USE || msg == A_EXECUTE) return headhunters_call(ent, call->item->code);
    return CAbilitySimpleSpell(ent, msg, call);
}

/* ---- Wand of Neutralization (AIdc) ---- */

/* It takes what does a friend harm and what does an enemy good. */
static uint32_t neutralize_side(edict_t *user, edict_t *target) {
    return S_SpellIsFriend(user, target) ? WC3_STATUS_BUFF_NEGATIVE : WC3_STATUS_BUFF_POSITIVE;
}

/* The nearest unit of the first one's side that has something to lose, Area away at most, centre to centre. A unit that
 * was dispelled has nothing left, so none is met twice. */
static edict_t *neutralize_next(edict_t *user, edict_t const *missile, edict_t const *last) {
    uint32_t const code = missile->class_id, side = missile->variation;
    float near = S_SpellNumber(code, ABILITY_NUMBER_AREA, S_SpellLevel(user, code));
    edict_t *next = NULL;
    FILTER_EDICTS(unit, unit != last && S_SpellAllowsAreaTarget(code, user, unit) &&
                  neutralize_side(user, unit) == side && S_DispelFinds(unit, side)) {
        float const dist = Vector2_distance(&unit->s.origin2, &last->s.origin2);
        if (dist > near || (next && dist == near)) continue;
        next = unit, near = dist;
    }
    return next;
}

/* DataA's mana loss and DataB's damage to an enemy's summons are 0 in the stock row and serve maps. */
static void neutralize_unit(edict_t *user, edict_t const *missile, edict_t *target) {
    uint32_t const code = missile->class_id, level = S_SpellLevel(user, code);
    float const mana = S_SpellData(code, level, 1), damage = S_SpellData(code, level, 2);
    G_SpawnAbilityEffectTarget(code, WC3_EFFECT_TARGET, 0, target, NULL, true);
    S_DispelUnitSide(target, missile->variation);
    if (target->inuse && mana > 0.0f) {
        target->mana.value = MAX(0.0f, target->mana.value - mana);
        G_InvalidateUnitInfoPanel(target);
    }
    if (target->inuse && damage > 0.0f && !S_SpellIsFriend(user, target) && S_DispelIsSummoned(target) &&
        !S_SummonIsDispelImmune(target))
        S_SpellDamage(target, user, damage);
}

/* The wand's one missile reaches a unit, dispels it and flies on to the next with what is left of the frame's way:
 * 1.29.2's went through eight Footmen 150 apart in 1.1 s, 900 a second all along. */
static void neutralize_hit(edict_t *missile) {
    edict_t *user = S_SpellProjectileOwner(missile), *target = S_SpellProjectileTarget(missile);
    float way = missile->velocity * FRAMETIME;
    while (user && S_SpellIsAliveTarget(target)) {
        vec3_t const to = G_UnitImpactPoint(target);
        vec3_t dir = Vector3_sub(&to, &missile->s.origin);
        float const dist = Vector3_len(&dir);
        if (dist > 0.0f) Vector3_normalize(&dir);
        if (dist > way) {
            missile->facing = atan2f(dir.y, dir.x);
            G_PushEntity3(missile, way, &dir);
            return;
        }
        G_PushEntity3(missile, dist, &dir);
        way -= dist;
        neutralize_unit(user, missile, target);
        if (!--missile->resources || !(target = neutralize_next(user, missile, target))) break;
        missile->goalentity = target;
        G_GetChannel(missile)->target_spawn_time = target->spawn_time;
    }
    if (!G_StartProjectileDeathPresentation(missile)) G_FreeEdict(missile);
}

static umove_t neutralize_move = { "stand", NULL, neutralize_hit, CAbilityItemChainDispel };

/* `resources` counts the units left to dispel (DataC), `variation` keeps the first one's side. */
static bool neutralize_launch(edict_t *user, uint32_t code, edict_t *target) {
    uint32_t const count = (uint32_t)MAX(0.0f, S_SpellData(code, S_SpellLevel(user, code), 3));
    cstring_t speed = S_SpellString(code, "Missilespeed", 0);
    float const rate = speed ? (float)atof(speed) : 0.0f;
    edict_t *missile;
    if (!count) return false;
    missile = S_SpawnUnitTargetSpellMissile(user, code, target, rate > 0 ? rate : NEUTRALIZE_AT_ONCE, &neutralize_move);
    if (!missile) return fprintf(stderr, "neutralize_launch: no edict for the missile, nothing dispelled\n"), false;
    missile->resources = count;
    missile->variation = neutralize_side(user, target);
    G_LaunchMissile(missile);
    return true;
}

/* 1.29.2 refuses a unit without anything to lose, and says what it wants. */
static bool neutralize_valid(edict_t *user, abilityCall_t const *call) {
    edict_t *target = call->target->entity;
    if (!S_SpellIsAliveTarget(target)) return false;
    uint32_t const side = neutralize_side(user, target);
    if (S_DispelFinds(target, side)) return true;
    G_ShowCommandErrorKey(call->entity, side == WC3_STATUS_BUFF_NEGATIVE ? "Neednegativebuff" : "Needpositivebuff", NULL);
    return false;
}

BZ_ABILITY_PROC(CAbilityItemChainDispel) {
    switch (msg) {
    case A_VALIDATE: return neutralize_valid(ent, call);
    case A_EXECUTE: return neutralize_launch(ent, call->item->code, call->target->entity);
    default: return CAbilitySimpleSpell(ent, msg, call);
    }
}
