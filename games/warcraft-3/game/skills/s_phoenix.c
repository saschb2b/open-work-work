#include "s_skills.h"
#include "../script/region_walk.h"

/* Stock Phoenix morphing uses unit objects, not a timed summon. In particular
 * neither Dispel Magic nor the generic summoned-unit limit may destroy hphx. */
#define PHOENIX_UNIT MAKEFOURCC('h','p','h','x') // rawcode; stock Phoenix unit restored when its egg hatches
#define PHOENIX_EGG MAKEFOURCC('h','p','x','e') // rawcode; stock temporary egg form during rebirth
#define PHOENIX_MORPH MAKEFOURCC('A','p','h','x') // rawcode; stock Phoenix Egg rebirth ability
#define PHOENIX_FIRE MAKEFOURCC('A','p','x','f') // rawcode; Phoenix Fire passive attack effect
#define PHOENIX_HATCH_MS 10000u // milliseconds; authored Phoenix Egg lifetime before rebirth completes
#define PHOENIX_FIRE_TICK_MS 1000u // milliseconds; authored cadence for Phoenix Fire self-damage ticks

static void phoenix_fire_impact(edict_t *missile);
static umove_t phoenix_fire_missile_move = { "stand", NULL, phoenix_fire_impact, CAbilityPhoenixFire };

static float phoenix_fire_missile_speed(uint32_t code) {
    cstring_t value = S_SpellString(code, "Missilespeed", 0);
    float speed;
    if (!value && G_AbilityCode(code) != code)
        value = S_SpellString(G_AbilityCode(code), "Missilespeed", 0);
    speed = value ? atof(value) : 0.0f;
    return speed > 0.0f ? speed : 900.0f;
}

/* Resolve a unit's Phoenix Morphing (Aphx or custom w3a alias) normal and egg
 * unit rawcodes from AbilityData DataA1 / UnitID1, falling back to stock
 * hphx/hpxe only when a minimal fixture omits those fields on stock Aphx. */
static bool phoenix_morph_types(edict_t const *ent, uint32_t *bird_out, uint32_t *egg_out) {
    abilityAliasRef_t const ref = S_ResolveAbilityAlias((edict_t *)ent, PHOENIX_MORPH);
    uint32_t bird, egg;
    if (!ref.alias) return false;
    bird = S_SpellDataId(ref.alias, ref.level, 1);
    egg = S_SpellUnitId(ref.alias, ref.level);
    if (ref.alias == PHOENIX_MORPH) {
        if (!bird) bird = PHOENIX_UNIT;
        if (!egg) egg = PHOENIX_EGG;
    }
    if (bird_out) *bird_out = bird;
    if (egg_out) *egg_out = egg;
    return bird != 0 || egg != 0;
}

static bool phoenix_egg_matches(edict_t const *egg, uint32_t unit_id) {
    uint32_t bird = 0, egg_id = 0;
    if (!egg || !egg->phoenix_hatch_ms) return false;
    if (phoenix_morph_types(egg, &bird, &egg_id)) return bird == unit_id;
    return unit_id == PHOENIX_UNIT && egg->class_id == PHOENIX_EGG;
}

/* The Blood Mage replaces an existing Phoenix with a normal unit, without
 * timed life, summon identity or summon-damage bonuses. Use the spell's UnitID
 * and each unit's Aphx DataA1/UnitID1 so custom w3u/w3a Phoenix/Egg pairs
 * follow the exact same rebirth and recast-replacement contract (1.29.2). */
void S_SummonPhoenix(edict_t *caster, uint32_t code) {
    uint32_t unit_id;
    vec2_t loc;
    float angle;
    edict_t *created;

    if (!caster || !code) return;
    unit_id = S_SpellUnitId(code, S_SpellLevel(caster, code));
    if (!unit_id) return;
    /* Recast replaces only this Blood Mage's previous Phoenix. The owner
     * pointer alone is insufficient: its edict slot may have been recycled. */
    FILTER_EDICTS(old, old->inuse && !M_IsDead(old) && old->s.player == caster->s.player &&
                  old->owner == caster &&
                  old->phoenix_owner_spawn_time == caster->spawn_time &&
                  (old->class_id == unit_id || phoenix_egg_matches(old, unit_id))) {
        /* Recast replacement is terminal; unlike combat death it must not
         * leave a second, independently hatching Phoenix Egg. */
        if (old->class_id == unit_id) old->aiflags |= AI_SCRIPT_EXPLODED;
        if (old->die) old->die(old, caster);
        else unit_die(old, caster);
    }
    loc = caster->s.origin2;
    angle = caster->facing;
    loc.x += cosf(angle) * MAX(64.0f, caster->collision + 32.0f);
    loc.y += sinf(angle) * MAX(64.0f, caster->collision + 32.0f);
    SP_FindEmptySpaceAround(caster, unit_id, &loc, &angle);
    created = SP_SpawnAtLocation(unit_id, caster->s.player, &loc);
    if (!created) return;
    created->owner = caster;
    created->phoenix_owner_spawn_time = caster->spawn_time;
    G_ActivateUnitFood(created);
    if (created->stand) created->stand(created);
    G_PublishSummonEvents(caster, created); /* 1.29.2 fires SUMMON for the Phoenix at EFFECT (#1379) */
}

BZ_ABILITY_PROC(CAbilityPhoenixMorphing) {
    uint32_t bird_id = 0, egg_id = 0;
    if (!ent) return false;
    /* Fix (#2824): previously gated on literal hphx/hpxe/Aphx, breaking custom w3u/w3a
     * Phoenix/Egg pairs. Retail 1.29.2 spawns Aphx's UnitID1 on death for any non-egg
     * carrier and hatches the egg back into Aphx's DataA1. */
    if (msg == A_DEATH && !(ent->aiflags & AI_SCRIPT_EXPLODED) &&
        phoenix_morph_types(ent, &bird_id, &egg_id) && egg_id && ent->class_id != egg_id) {
        edict_t *egg = SP_SpawnAtLocationNoBirth(egg_id, ent->s.player, &ent->s.origin2);
        if (!egg) return false;
        egg->arrival = ARRIVAL_NONE; /* 1.29.2's egg enters no region (enter-ways.j) */
        egg->owner = ent->owner;
        egg->phoenix_owner_spawn_time = ent->phoenix_owner_spawn_time;
        egg->phoenix_hatch_ms = G_Time() + PHOENIX_HATCH_MS;
        G_ActivateUnitFood(egg);
        if (egg->stand) egg->stand(egg);
        /* The Phoenix dies normally for triggers, scores and experience, but
         * its old visual must not overlap the newly created egg or yield a corpse. */
        ent->aiflags |= AI_CORPSE_UNRAISABLE | AI_CORPSE_NO_DECAY;
        ent->s.renderfx |= RF_HIDDEN;
        ent->wait = FRAMETIME / 1000.0f;
        return true;
    }
    if (msg == A_UPDATE && ent->phoenix_hatch_ms && !M_IsDead(ent) &&
        (int32_t)(G_Time() - ent->phoenix_hatch_ms) >= 0) {
        if (!phoenix_morph_types(ent, &bird_id, &egg_id) && ent->class_id == PHOENIX_EGG)
            bird_id = PHOENIX_UNIT;
        if (!bird_id || !G_TransformUnitType(ent, bird_id)) return false;
        ent->phoenix_hatch_ms = 0;
        ent->phoenix_fire_next_ms = 0;
        G_SetHealth(ent, ent->health.max_value);
        if (ent->stand) ent->stand(ent);
        return true;
    }
    return CAbilityPassive(ent, msg, call);
}

/* Each source owns one independent burn on each victim. Repeated hits refresh
 * its duration without moving the next 1-second tick; the shared timed-status
 * dispatcher and source-incarnation guard handle save/load and slot reuse. */
static void phoenix_fire_burn(edict_t *target, heroabilitystatus_t *slot) {
    edict_t *source = S_SpellStatusSource(slot);
    /* The flame keeps burning until its authored duration expires, even if
     * the Phoenix has died or its edict slot has been recycled. In that case
     * apply damage without attributing it to a different unit incarnation. */
    while (unit_status_take_due_tick(slot, PHOENIX_FIRE_TICK_MS, G_Time())) {
        int const damage = (int)MAX(0.0f, S_SpellData(slot->data, slot->rank, 2));
        if (damage > 0) S_SpellTickDamage(target, source, damage, TICK_PLAIN);
        if (M_IsDead(target)) break;
    }
}

static void phoenix_fire_impact(edict_t *missile) {
    edict_t *target = S_SpellProjectileTarget(missile);
    edict_t *source = S_SpellProjectileOwner(missile);
    if (source && S_SpellIsAliveTarget(target) &&
        S_SpellIsEnemy(source, target) && S_SpellAllowsTarget(missile->class_id, source, target)) {
        uint32_t const level = MAX(1u, S_SpellLevel(source, missile->class_id));
        float const duration = S_SpellHeroDuration(missile->class_id, level, target);
        if (S_SpellTouch(target, source) && S_SpellDamage(target, source, (int)missile->damage) && !M_IsDead(target) &&
            duration > 0.0f) {
            cstring_t buff = S_SpellBuffId(missile->class_id, level);
            status_application_t app;
            heroabilitystatus_t *slot;
            if (!buff) buff = "Bpxf"; /* ROC data can omit BuffID. */
            slot = unit_findstatussource(target, FS_SLKKey(buff), source);
            if (slot && slot->stack_policy == WC3_STATUS_STACK_INDEPENDENT &&
                slot->source_ability == missile->class_id) {
                slot->timestamp = G_Time() + (uint32_t)(duration * 1000.0f);
                slot->duration_ms = (uint32_t)(duration * 1000.0f);
                unit_status_invalidate_update_mask(target);
            } else {
                app = (status_application_t){
                    .buff = buff, .level = level, .duration = duration,
                    .source_ability = missile->class_id, .data = missile->class_id,
                    .source = source, .rank = level,
                    .stack_policy = WC3_STATUS_STACK_INDEPENDENT,
                    .buff_flags = WC3_STATUS_BUFF_NEGATIVE | WC3_STATUS_BUFF_MAGICAL
                };
                slot = unit_applystatus(target, &app);
                if (slot) slot->next_tick = G_Time() + PHOENIX_FIRE_TICK_MS;
            }
            /* Bpxf's TargetArt burns on the target while the status lasts (unit_applystatus); a second one-shot copy
             * of the same model on every hit drew it twice. */
        }
    }
    G_FreeEdict(missile);
}

/* One Phoenix Fire instance shoots at the nearest allowed enemy in its area once its own clock is due. Every instance
 * keeps a clock of its own: custom maps arm units with several Apxf items, and with items that list one alias two to
 * four times, and each of them fires. Returns false when the alias has no usable level row. */
static bool phoenix_fire_shoot(edict_t *ent, uint32_t alias, uint32_t level, uint32_t *next_ms) {
    abilityLevel_t const *row = G_AbilityLevel(alias, level);
    uint32_t const now = G_Time();
    edict_t *best = NULL, *best_unburned = NULL, *missile;
    float best_dist = 0.0f, best_unburned_dist = 0.0f;
    cstring_t const buff = S_SpellBuffId(alias, level);
    uint32_t const burn_code = buff && strlen(buff) >= 4 ? FS_SLKKey(buff) : MAKEFOURCC('B','p','x','f');
    if (!row || row->area <= 0.0f) return false;
    if (*next_ms && (int32_t)(now - *next_ms) < 0) return true;
    FILTER_EDICTS(target, target != ent && S_SpellIsAliveTarget(target) && S_SpellIsEnemy(ent, target)) {
        float const dx = target->s.origin2.x - ent->s.origin2.x, dy = target->s.origin2.y - ent->s.origin2.y;
        float dist;
        if (fabsf(dx) > row->area || fabsf(dy) > row->area) continue;
        dist = dx * dx + dy * dy;
        if (dist > row->area * row->area || !S_SpellAllowsTarget(alias, ent, target)) continue;
        if (!unit_findstatussource(target, burn_code, ent) &&
            (!best_unburned || dist < best_unburned_dist)) {
            best_unburned = target;
            best_unburned_dist = dist;
        }
        if (!best || dist < best_dist) { best = target; best_dist = dist; }
    }
    if (best_unburned) best = best_unburned;
    if (!best) return true;
    *next_ms = now + (uint32_t)(MAX(0.05f, row->cool) * 1000.0f);
    /* Apxf has a separate feather missile rather than consuming the Phoenix's
     * ordinary attack. The effect/caster and its travelling art are game-owned. */
    missile = S_SpawnUnitTargetSpellMissile(ent, alias, best, phoenix_fire_missile_speed(alias),
                                            &phoenix_fire_missile_move);
    if (missile) missile->damage = (uint32_t)MAX(0.0f, S_SpellData(alias, level, 1));
    return true;
}

BZ_ABILITY_PROC(CAbilityPhoenixFire) {
    abilityAliasRef_t ability;
    bool shot = false;
    if (msg == A_STATUS_TICK && call && call->status.slot) {
        phoenix_fire_burn(ent, call->status.slot);
        return true;
    }
    if (msg == A_STATUS_DEATH && call && call->status.slot) {
        unit_expirestatus(ent, call->status.slot);
        return true;
    }
    if (msg != A_UPDATE || !S_AuraUnitActive(ent) ||
        G_UnitHasFlag(ent, UNIT_FLAG_PAUSED) ||
        unit_hasstatusstate(ent, WC3_STATUS_STATE_STUNNED))
        return CAbilityPassive(ent, msg, call);
    /* TODO: the unit's own Apxf abilities share edict_t.phoenix_fire_next_ms, so only the first one fires. A unit
     * listing two (one custom map's tower lists A002 twice in uabi) needs a clock per ability on the unit. */
    ability = S_ResolveAbilityAlias(ent, PHOENIX_FIRE);
    if (ability.alias) shot = phoenix_fire_shoot(ent, ability.alias, ability.level, &ent->phoenix_fire_next_ms);
    /* Each carried item's Apxf entries fire on the item's own clocks, by their place in its abilList: an item that
     * lists an alias twice fires twice, and a cannon moved to another unit keeps its cooldown. Previously only the
     * unit's own list was read and Apxf items never fired. */
    if (G_InventoryCanUseItems(ent)) FOR_LOOP(slot, G_InventoryCapacity(ent)) {
        edict_t *const item = G_InventoryItem(ent, slot);
        item_t *const held = item ? G_GetItem(item) : NULL;
        cstring_t const list = held ? G_ItemAbilityList(item) : NULL;
        uint32_t index = 0;
        if (!list) continue;
        PARSE_LIST(list, token, parse_segment) {
            if (index >= MAX_ITEM_ABILITIES) break; /* the World Editor's limit; no retail item lists more */
            uint32_t const alias = strlen(token) == 4 ? FS_SLKKey(token) : 0;
            abilityitem_t const entry = alias ? S_AbilityItem(alias) : (abilityitem_t){ 0 };
            if (entry.ability && entry.ability->proc == CAbilityPhoenixFire)
                shot |= phoenix_fire_shoot(ent, alias, 1, &held->phoenix_fire_next_ms[index]);
            index++;
        }
    }
    return shot;
}
