#include "s_skills.h"
#include "s_hit_clock.h"

/* Name=Immolation
 * Ubertip="Immolates nearby enemy units, dealing damage over time."
 * Untip="Deactivate Immolation"
 * Unubertip=""
 */
/* Immolation's DataA is damage per second, DataB is mana drain per second,
 * and Area is its self-centered radius. Mana drain is distributed over seven substeps per second
 * (one point each for stock DataB=7); damage remains a one-second pulse. */
#define IMMOLATION_TICK_MS 1000 // milliseconds; authored damage is per second
#define IMMOLATION_MANA_RATE 7 // substeps/second; preserves stock one-point mana drain cadence
#define ID_PERMANENT_IMMOLATION MAKEFOURCC('A','N','p','i')
#define ID_PIG_IMMOLATION MAKEFOURCC('A','p','i','g')

/* The buff an Immolation keeps on its holder: the one its row names, with the fire its Targetart shows, and the family's
 * own where the row has none (ROC's table has no BuffID column). Fix (#3156): every kind wore BEim, the Demon Hunter's
 * green fire. 1.29.2 (input-immolation.j) gives the Fire panda Bpig, red, and an Infernal BNpi, which shows nothing. */
static cstring_t immolation_buff(uint32_t code, uint32_t level) {
    uint32_t const family = G_AbilityCode(code);
    cstring_t const buff = S_SpellBuffId(code, level);
    return buff ? buff : family == ID_PERMANENT_IMMOLATION ? "BNpi" : family == ID_PIG_IMMOLATION ? "Bpig" : "BEim";
}

/* The holder's own status: of the ability it has for good, or of the one it lights. The source tells it from the same
 * buff laid on this unit by someone else's. */
heroabilitystatus_t *S_ImmolationStatus(edict_t *ent, bool permanent) {
    FOR_LOOP(i, ent && ent->unit_state ? MAX_UNIT_STATUSES : 0) {
        heroabilitystatus_t *slot = ent->unit_state->statuses + i;
        if (!slot->level || !slot->source_ability || slot->source != ent) continue;
        ability_t const *ability = S_AbilityItem(slot->source_ability).ability;
        if (ability && ability->proc == CAbilityImmolation && !(ability->flags & AB_PASSIVE) == !permanent) return slot;
    }
    return NULL;
}

/* Passive permanent immolation is enabled by owning the ability: no click,
 * upkeep mana, or toggled stance. Its saveable status provides a
 * one-second deadline without introducing a new edict field. */
bool S_UpdatePermanentImmolation(edict_t *ent, bool landing) {
    abilityAliasRef_t passive;
    heroabilitystatus_t *status;
    abilityLevel_t const *row;
    if (!ent || !ent->unit_state || !S_AuraUnitActive(ent)) return false;
    passive = S_ResolveAbilityAlias(ent, ID_PERMANENT_IMMOLATION);
    if (!passive.alias) passive = S_ResolveAbilityAlias(ent, ID_PIG_IMMOLATION);
    /* Permanent Immolation rows can be authored as standalone passive IDs
     * whose code= points to themselves. The shared alias resolver correctly
     * treats those as their own family, so query concrete ownership too. */
    if (!passive.alias && G_ActorHasSkill(ent, "ANpi"))
        passive = (abilityAliasRef_t){ .alias = ID_PERMANENT_IMMOLATION, .level = 1 };
    if (!passive.alias && G_ActorHasSkill(ent, "Apig"))
        passive = (abilityAliasRef_t){ .alias = ID_PIG_IMMOLATION, .level = 1 };
    /* A Cloak of Flames whose row is coded as ANpi burns by itself (CAbilityItemImmolation). */
    ability_t const *ability = S_AbilityItem(passive.alias).ability;
    if (!ability || ability->proc != CAbilityImmolation) return false;
    cstring_t const buff = immolation_buff(passive.alias, passive.level);
    status = S_ImmolationStatus(ent, true);
    if (status && status->code != FS_SLKKey(buff)) {
        unit_removestatus(ent, status, STATUS_REMOVE_SCRIPT);
        status = NULL;
    }
    if (!status) {
        status_application_t const app = {
            .buff = buff, .level = passive.level, .source_ability = passive.alias,
            .data = passive.alias, .source = ent, .rank = passive.level,
            .buff_flags = WC3_STATUS_BUFF_TARGET_ART
        };
        status = unit_applystatus(ent, &app);
        if (!status) return true;
        /* #2453: both 1.29.2 orders gave 50 at 1.300 s, then the passive at 1.310 s. */
        status->next_tick = landing ? S_CastTime() + 10u : G_Time() + IMMOLATION_TICK_MS;
    }
    /* A custom map may change ability rank while the passive is running. */
    status->data = passive.alias;
    status->source_ability = passive.alias;
    status->rank = passive.level;
    row = G_AbilityLevel(passive.alias, passive.level);
    if (!status->next_tick) status->next_tick = G_Time() + IMMOLATION_TICK_MS;
    while ((int32_t)(S_CastTime() - status->next_tick) >= 0) {
        float const damage = MAX(0.0f, row->data[0].number);
        float const area = MAX(0.0f, row->area);
        /* Advance before damage: target deaths may dispatch status callbacks. */
        status->next_tick += IMMOLATION_TICK_MS;
        if (damage <= 0.0f || area <= 0.0f) continue;
        uint32_t const serial = ent->serial, code = status->code, instance = status->instance_id;
        FILTER_EDICTS(target, target != ent && S_SpellIsAliveTarget(target) &&
                      S_SpellHurtsSide(passive.alias, ent, target) && G_UnitTargetType(target) == TARG_GROUND &&
                      Vector2_distance(&target->s.origin2, &ent->s.origin2) <= area) {
            uint32_t const victim = target->serial;
            if (S_PulseDamage(target, ent, code, PULSE_IMMOLATION, damage, IMMOLATION_TICK_MS) &&
                target->inuse && target->serial == victim && !G_IsDeferredFree(target)) G_SpawnBuffSpecialArt(code, target);
            if (!ent->inuse || ent->serial != serial || G_IsDeferredFree(ent) || M_IsDead(ent) ||
                unit_findstatus(ent, code) != status || status->instance_id != instance || !status->next_tick) return true;
        }
    }
    return true;
}
/* Item Immolation (AIcf) has its own buff and a held-item source. Never
 * reuse the toggle's or the permanent one's status: an equipped Cloak cannot
 * switch off a unit's unrelated ANpi or active AEim ability. A single item family
 * produces one fire pulse, even when multiple identical items are held; the
 * exact retail stacking contract remains a separate retail test. */
#define ID_ITEM_IMMOLATION MAKEFOURCC('A','I','c','f')

static uint32_t item_immolation_owned(edict_t *unit, edict_t const *exclude) {
    if (!unit || !unit->unit_state) return 0;
    if (G_InventoryCanUseItems(unit)) FOR_LOOP(i, G_InventoryCapacity(unit)) {
        edict_t *item = G_InventoryItem(unit, i);
        cstring_t list;
        if (!item || item == exclude) continue;
        list = G_ItemAbilityList(item);
        if (!list) continue;
        PARSE_LIST(list, token, parse_segment) {
            uint32_t code;
            abilityitem_t registered;
            if (strlen(token) != 4) continue;
            code = FS_SLKKey(token);
            registered = S_AbilityItem(code);
            if (registered.ability && registered.ability->proc == CAbilityItemImmolation)
                return code;
        }
    }
    if (G_ActorHasSkill(unit, "AIcf")) return ID_ITEM_IMMOLATION;
    return 0;
}

static heroabilitystatus_t *item_immolation_status(edict_t *unit) {
    if (!unit || !unit->unit_state) return NULL;
    FOR_LOOP(i, MAX_UNIT_STATUSES) {
        heroabilitystatus_t *slot = unit->unit_state->statuses + i;
        abilityitem_t item;
        if (!slot->level || !slot->source_ability) continue;
        item = S_AbilityItem(slot->source_ability);
        if (item.ability && item.ability->proc == CAbilityItemImmolation)
            return slot;
    }
    return NULL;
}

static void item_immolation_update(edict_t *unit, edict_t const *excluded, bool tick) {
    uint32_t code = item_immolation_owned(unit, excluded);
    heroabilitystatus_t *status = item_immolation_status(unit);
    cstring_t buff;
    if (!unit || !unit->unit_state) return;
    if (!code || M_IsDead(unit)) {
        if (status) unit_removestatus(unit, status, STATUS_REMOVE_SCRIPT);
        return;
    }
    buff = S_SpellBuffId(code, 1);
    if (!buff || strlen(buff) < 4) return;
    if (status && status->code != FS_SLKKey(buff)) {
        unit_removestatus(unit, status, STATUS_REMOVE_SCRIPT);
        status = NULL;
    }
    if (!status) {
        status = S_SpellApplyTimedStatusFromAbility(unit, code, 1, buff, 0.0f);
        if (!status) return;
        unit_status_enabletargetart(unit, status, "origin");
        status->next_tick = G_Time() + IMMOLATION_TICK_MS;
    }
    status->data = code;
    status->source_ability = code;
    status->rank = 1;
    if (!status->next_tick) status->next_tick = G_Time() + IMMOLATION_TICK_MS;
    if (!tick || !S_AuraUnitActive(unit)) return;
    while ((int32_t)(G_Time() - status->next_tick) >= 0) {
        float const damage = MAX(0.0f, S_SpellData(code, 1, 1));
        float const area = MAX(0.0f, S_SpellNumber(code, ABILITY_NUMBER_AREA, 1));
        status->next_tick += IMMOLATION_TICK_MS;
        if (damage <= 0.0f || area <= 0.0f) continue;
        /* AIcf targs excludes friendlies and air, but does NOT require
         * organic units (ANpi does). Mechanical ground enemies are valid. */
        FILTER_EDICTS(target, target != unit && S_SpellIsAliveTarget(target) &&
                      S_SpellAllowsAreaTarget(code, unit, target) &&
                      Vector2_distance(&target->s.origin2, &unit->s.origin2) <= area)
            if (S_PulseDamage(target, unit, FS_SLKKey(buff), PULSE_IMMOLATION, damage, IMMOLATION_TICK_MS))
                G_SpawnBuffSpecialArt(status->code, target);
    }
}

BZ_ABILITY_PROC(CAbilityItemImmolation) {
    switch (msg) {
    case A_ITEM_ADD:
    case A_ENABLE:
        item_immolation_update(ent, NULL, false);
        return true;
    case A_ITEM_REMOVE:
        item_immolation_update(ent, call ? call->source_item : NULL, false);
        return true;
    case A_DISABLE:
        if (ent && ent->unit_state) {
            heroabilitystatus_t *status = item_immolation_status(ent);
            if (status) unit_removestatus(ent, status, STATUS_REMOVE_SCRIPT);
        }
        return true;
    case A_UPDATE:
        if (ent && ent->unit_state) item_immolation_update(ent, NULL, true);
        return true;
    default:
        return CAbilityPassive(ent, msg, call);
    }
}

BZ_ABILITY_PROC(CAbilityImmolation) {
    heroabilitystatus_t *status;
    uint32_t code;
    if (msg == A_TOGGLE_ON)
        return S_ImmolationStatus(ent, false) != NULL;
    if (msg == A_UPDATE) {
        /* One Immolation at a time burns a unit in 1.29.2, so the toggle beside the permanent one only drains mana. */
        bool const permanent = S_UpdatePermanentImmolation(ent, false);
        if (!ent || !ent->inuse || !ent->unit_state || !S_AuraUnitActive(ent)) return true;
        status = S_ImmolationStatus(ent, false);
        if (!status || !status->level || !status->data) return true;
        if (!status->next_tick) status->next_tick = G_Time() + (IMMOLATION_TICK_MS + IMMOLATION_MANA_RATE - 1) / IMMOLATION_MANA_RATE;
        while (status->level && status->next_tick && G_Time() >= status->next_tick) {
            abilityLevel_t const *row;
            float damage, mana_drain, area;
            uint32_t level;
            code = status->data;
            level = status->rank ? status->rank : MAX(1u, S_SpellLevel(ent, code));
            row = G_AbilityLevel(code, level);
            damage = row->data[0].number;
            mana_drain = row->data[1].number;
            area = row->area;
            if (!permanent && damage > 0.0f && area > 0.0f && (status->duration_ms + 1) % IMMOLATION_MANA_RATE == 0) {
                FILTER_EDICTS(target, target != ent && S_SpellIsAliveTarget(target) &&
                              S_SpellHurtsSide(code, ent, target) && G_UnitTargetType(target) == TARG_GROUND &&
                              !G_UnitIsStructure(target) && !G_UnitIsMechanical(target) &&
                              Vector2_distance(&target->s.origin2, &ent->s.origin2) <= area) {
                    /* The buff's Specialart burns each unit the pulse damages, as 1.29.2 shows (issue #607). */
                    if (S_PulseDamage(target, ent, status->code, PULSE_IMMOLATION, damage, IMMOLATION_TICK_MS))
                        G_SpawnBuffSpecialArt(status->code, target);
                }
            }
            /* Damage timing must not depend on DataB. The old variable step
             * count changed DPS for custom rates and never ticked at DataB=0. */
            uint32_t const step = status->duration_ms + 1;
            uint32_t const elapsed_ms = (uint32_t)(((uint64_t)step * IMMOLATION_TICK_MS + IMMOLATION_MANA_RATE - 1) / IMMOLATION_MANA_RATE);
            uint32_t const next_ms = (uint32_t)(((uint64_t)(step + 1) * IMMOLATION_TICK_MS + IMMOLATION_MANA_RATE - 1) / IMMOLATION_MANA_RATE);
            status->duration_ms = step;
            status->next_tick += next_ms - elapsed_ms;
            if (mana_drain > 0.0f) {
                ent->mana.value = MAX(0.0f, ent->mana.value - mana_drain / IMMOLATION_MANA_RATE);
                G_InvalidateUnitInfoPanel(ent);
                if (ent->mana.value <= 0.0f) {
                    unit_removestatus(ent, status, STATUS_REMOVE_SCRIPT);
                    G_InvalidateUnitInfoPanel(ent);
                    G_InvalidateUnitCommands(ent);
                    return true;
                }
            }
        }
        return true;
    }
    if (msg != A_EXECUTE) return CAbilitySimpleSpell(ent, msg, call);
    code = call && call->item ? call->item->code : 0;
    if (!code || !ent || !ent->unit_state) return true;
    status = S_ImmolationStatus(ent, false);
    if (status) {
        unit_removestatus(ent, status, STATUS_REMOVE_SCRIPT);
        G_InvalidateUnitInfoPanel(ent);
        G_InvalidateUnitCommands(ent);
        return true;
    }
    {
        uint32_t const level = MAX(1u, S_SpellLevel(ent, code));
        status_application_t application = {
            .buff = immolation_buff(code, level), .level = 1, .data = code,
            .source_ability = code, .source = ent, .rank = level,
            .buff_flags = WC3_STATUS_BUFF_TARGET_ART
        };
        /* Lighting it is an instant cast (AB_INSTANT, #1381): the cast paid the cost before this effect, as 1.29.2's
         * FINISH read it spent. It paid here before, which the cast would now charge twice. */
        if (!(status = unit_applystatus(ent, &application))) return true;
        status->duration_ms = 0;
        status->next_tick = G_Time() + (IMMOLATION_TICK_MS + IMMOLATION_MANA_RATE - 1) / IMMOLATION_MANA_RATE;
        G_InvalidateUnitInfoPanel(ent);
        G_InvalidateUnitCommands(ent);
    }
    return true;
}

/* Cold Arrows is an attack modifier. The selected autocast alias controls
 * attack damage and projectile presentation; clicking the command button
 * opens the same one-shot target order used by Searing Arrows. */
BZ_ABILITY_PROC(CAbilityColdArrows) {
    uint32_t const code = call && call->item ? call->item->code : 0;
    bool const active = ent && ent->unit_state && ent->unit_state->autocast == code;
    switch (msg) {
    case A_TOGGLE_ON: return active;
    case A_AUTOCAST_ON: return active;
    case A_AUTOCAST_SET: return true;
    /* "coldarrows" and "uncoldarrows" select the autocast as the right-click does; CAbilitySimpleSpell's cast would
     * flip it whatever the order said (issue #510). */
    case A_ORDER: return S_SpellToggleOrder(ent, call, true);
    case A_ISSUED_TARGET_ORDER: return S_SpellArrowOrder(ent, call, S_ColdArrowsIssueOrder);
    default: return CAbilitySimpleSpell(ent, msg, call);
    }
}

/* Name=War Stomp
 * Ubertip="Slams the ground, dealing <AOws,DataA1> damage to nearby enemy land units and stunning them for <AOws,Dur1> seconds."
 */
BZ_SIMPLE_SPELL_PROC(AbilityStomp) {
    uint32_t level = S_SpellLevel(caster, spell->code);
    float radius = S_SpellNumber(spell->code, ABILITY_NUMBER_AREA, level);
    float const damage = S_SpellData(spell->code, level, 1);

    G_SpawnAbilityEffectTarget(spell->code, WC3_EFFECT_CASTER, 0, caster, NULL, true);

#define WAR_STOMP_HITS(t) ((t)->inuse && (t) != caster && S_SpellIsAliveTarget(t) && \
                           S_SpellHurtsSide(spell->code, caster, t) && G_UnitTargetType(t) == TARG_GROUND && \
                           !G_UnitIsStructure(t) && !G_UnitIsMechanical(t) && \
                           S_SpellInArea(t, &caster->s.origin2, radius))
    FILTER_EDICTS(target, WAR_STOMP_HITS(target)) {
        float const duration = S_SpellResistantDuration(spell->code, level, target);
        if (S_SpellDamage(target, caster, damage) && !M_IsDead(target) && duration > 0.0f)
            S_DisableSource(S_SpellApplyStun(target, duration), caster, spell->code);
    }
#undef WAR_STOMP_HITS
}

/* Name=Endurance Aura
 * Ubertip="Increases nearby friendly units' movement speed and attack rate."
 */
/* Name=Mana Burn
 * Ubertip="Sends a bolt of negative energy that burns a target enemy unit's mana and deals damage proportional to the amount of mana burned."
 */
/* 1.29.2 refuses the order on a unit that has no mana pool (Units\CommandStrings.txt: Targetmanauser, "Must
 * target a unit with mana."). The order used to be accepted and the mana spent on nothing. */
static bool mana_burn_validate(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
    (void)caster; (void)spell;
    return st.entity && st.entity->mana.max_value > 0.0f;
}

/* The bolt lands: burn DataA of the target's mana and deal as much damage. A target or caster gone before it lands
 * ends the burn, as Chain Lightning ends; 1.29.2's answer is not measured. */
void mana_burn_think(edict_t *thinker) {
    edict_t *const caster = S_SpellChannelOwner(thinker), *target = thinker->goalentity;
    if (!caster || !target || target->spawn_time != thinker->damage || !S_SpellIsAliveTarget(target)) {
        G_FreeEdict(thinker);
        return;
    }
    if (G_Time() < thinker->freetime) return;
    float const amount = MIN(target->mana.value, thinker->wait);
    G_SpawnAbilityEffectTarget(thinker->class_id, WC3_EFFECT_TARGET, 0, target, NULL, true);
    target->mana.value -= amount;
    if (amount > 0.0f) {
        char buf[24];
        snprintf(buf, sizeof(buf), "-%d", (int)amount);
        G_CombatFloatingText(target, "ManaBurn", buf);
        S_SpellDamage(target, caster, amount); /* fraction and all: 75.5 off a Sorceress in 1.29.2 (#3182) */
    }
    G_FreeEdict(thinker);
}

/* Fix (#3185): the mana burned as the spell was cast. 1.29.2 burns it when the bolt gets there, DataB ("Emb2", the
 * bolt delay, 0.25 s) after the EFFECT event (input-lightning-spells.j). */
static void mana_burn_execute(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
    edict_t *target = st.entity, *thinker;
    uint32_t level = S_SpellLevel(caster, spell->code);

    G_SpawnAbilityLightning(&(abilityLightningParams_t){
        .ability_id = spell->code, .index = 0, .source = caster, .target = target,
        /* Fix (#3165): the bolt stood for 300 ms. 1.29.2's takes DataC ("Emb3", 1 s) to fade out. */
        .duration_ms = G_LightningMs(S_SpellData(spell->code, level, 3)),
        .fade_ms = G_LightningMs(S_SpellData(spell->code, level, 3)),
    });
    if (!(thinker = G_Spawn())) return;
    thinker->class_id = spell->code;
    thinker->svflags |= SVF_NOCLIENT;
    thinker->owner = caster;
    G_AddChannel(thinker);
    G_GetChannel(thinker)->owner_spawn_time = caster->spawn_time;
    thinker->goalentity = target;
    thinker->damage = target->spawn_time;
    thinker->wait = S_SpellData(spell->code, level, 1);
    thinker->freetime = S_CastTime() + (uint32_t)(MAX(0.0f, S_SpellData(spell->code, level, 2)) * 1000.0f + 0.5f);
    thinker->think = mana_burn_think;
    mana_burn_think(thinker); /* a delay of 0 burns at once */
}

BZ_VALIDATED_SPELL_PROC(AbilityManaBurn, mana_burn_validate, mana_burn_execute)

#define UNIT_CLASS_UNDEAD 14u // common.j's UNIT_TYPE_UNDEAD, the units Dark Ritual takes; not every undead race unit is one

/* Name=Dark Ritual
 * Ubertip="Sacrifices a friendly non-Hero unit, converting a percentage of its hit points into mana for the caster."
 * Dark Ritual converts the authored fraction of an allied non-hero's maximum
 * life into caster mana, then uses the normal damage/death path to sacrifice it. Fix (#3065): it took any own or
 * allied unit. 1.29.2 takes an own unit classified undead alone, Player 0's Footman, Meat Wagon and Destroyer refused,
 * its Ghoul, Crypt Fiend, Zombie and orc skeleton taken (spell-order-targets.j, spell-order-forms.j). */
static bool dark_ritual_validate(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
    (void)spell;
    return caster && st.entity && st.entity != caster && S_SpellIsAliveTarget(st.entity) &&
           caster->s.player == st.entity->s.player && !G_UnitIsHero(st.entity) &&
           G_UnitHasClassification(st.entity, UNIT_CLASS_UNDEAD) &&
           !G_UnitIsStructure(st.entity) && caster->mana.value < caster->mana.max_value;
}

static void AbilityDarkRitual_Execute(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
    edict_t *target = st.entity;
    uint32_t level = S_SpellLevel(caster, spell->code);
    /* Retail Dark Ritual converts a percentage of the sacrificed unit's current HP. */
    float mana = target->health.value * S_SpellData(spell->code, level, 1);

    G_SpawnAbilityEffectTarget(spell->code, WC3_EFFECT_TARGET, 0, target, NULL, true);
    caster->mana.value = MIN(caster->mana.max_value, caster->mana.value + mana);
    G_SpawnAbilityEffectTarget(spell->code, WC3_EFFECT_CASTER, 0, caster, NULL, true);
    target->aiflags |= AI_CORPSE_UNRAISABLE | AI_CORPSE_NO_DECAY;
    if (target->die) target->die(target, caster);
    else unit_die(target, caster);
}

BZ_ABILITY_PROC(CAbilityDarkRitual) {
    abilityitem_t const *spell = call ? call->item : NULL;
    if (msg == A_COMMAND) {
        edict_t *clent = call ? call->entity : NULL;
        edict_t *caster = clent && clent->client ? G_GetMainSelectedUnit(clent->client) : ent;
        if (caster && caster->mana.max_value > 0.0f && caster->mana.value >= caster->mana.max_value) {
            G_ShowCommandErrorKey(clent, "Manamaxed", NULL);
            return true;
        }
    } else if (msg == A_VALIDATE) {
        spellTarget_t target = call && call->target ? *call->target : MAKE(spellTarget_t, .type = SPELL_TARGET_NONE);
        return dark_ritual_validate(ent, target, spell);
    } else if (msg == A_EXECUTE) {
        spellTarget_t target = call && call->target ? *call->target : MAKE(spellTarget_t, .type = SPELL_TARGET_NONE);
        AbilityDarkRitual_Execute(ent, target, spell);
        return true;
    }
    return CAbilitySimpleSpell(ent, msg, call);
}

/* Name=Frost Armor
 * Ubertip="Creates a shield of frost around a target friendly unit. The shield adds <ACfu,DataB1> armor and slows melee units that attack it for <ACfu,Dur1> seconds. Lasts <ACfu,DataA1> seconds."
 * Untip="Right-click to activate auto-casting."
 * Unubertip="Right-click to deactivate auto-casting."
 */
static void AbilityFrostArmor_Execute(edict_t *caster, spellTarget_t st, abilityitem_t const *spell);

/* The buff a Frost Armor row applies: the first BuffID (the creep rows author `BUfa,Bfro`). */
static cstring_t frost_armor_buff(uint32_t code, uint32_t level) {
    cstring_t buff = S_SpellBuffId(code, level);
#if BZ_COMPAT_WORKAROUNDS
    /* RoC AbilityData omits BuffID; the stock Frost Armor status is BUfa. */
    if ((!buff || strlen(buff) < 4) && (G_AbilityCode(code) == MAKEFOURCC('A','U','f','a') ||
                  G_AbilityCode(code) == MAKEFOURCC('A','U','f','u') ||
                  G_AbilityCode(code) == MAKEFOURCC('A','C','f','u')))
        buff = "BUfa";
#endif
    return buff;
}

/* The friend an enemy attack just reached its damage point on, while A_FRIEND_ATTACKED is answered; NULL otherwise. */
static edict_t *frost_armor_victim;

/* Autocast's reason to cast (`auto=AUfu`: the Lich's autocast variant and the creeps carrying ACf2, ACfu): the
 * friend, the caster included as the list names `self`, that an enemy attack has just reached (S_AttackDamagePoint).
 * The shared acquisition then passes over it if it has Frost Armor already (S_SpellTargetHasOwnBuff, the row's first
 * BuffID token: BUfa, not the attackers' Bfro) or is out of range. Fix (#1631): 1.29.2's Lich ordered it at the
 * friend as the attack's damage point came, at itself when it was attacked, never at an idle friend or one only
 * attacking (autocast-friend-pick.j); the engine took the nearest friend on its scan, the Lich first. */
static bool frost_armor_sense(edict_t *caster, uint32_t code, edict_t *target) {
    (void)code;
    return target == frost_armor_victim && S_SharesSpells(caster, target);
}

BZ_ABILITY_PROC(CAbilityFrostArmor) {
    if (msg == A_MELEE_ATTACKED) {
        heroabilitystatus_t const *status = call ? call->status.slot : NULL;
        edict_t *attacker = call ? call->entity : NULL;
        if (status && attacker && !M_IsDead(attacker)) {
            uint32_t const level = status->rank ? status->rank : status->level;
            S_SpellApplyTimedStatus(attacker, "Bfro", level,
                                    S_SpellResistantDuration(status->source_ability, level, attacker));
        }
        return 0;
    }
    if (msg == A_EXECUTE) {
        spellTarget_t target = call && call->target ? *call->target : MAKE(spellTarget_t, .type = SPELL_TARGET_NONE);
        AbilityFrostArmor_Execute(ent, target, call ? call->item : NULL);
        return true;
    }
    /* Not on the scan: only an attack on a friend is a reason (frost_armor_sense). */
    if (msg == A_AUTOCAST_ACQUIRE) return false;
    if (msg == A_FRIEND_ATTACKED && call && call->item && call->entity) {
        bool cast;
        frost_armor_victim = call->entity;
        cast = S_AutocastAcquireSensed(ent, call->item->code, frost_armor_sense);
        frost_armor_victim = NULL;
        return cast;
    }
    /* The parent answers the autocast selection: this procedure refused it, so ACf2's AB_AUTOCAST row could not
     * be switched on. AUfa and ACfa have no autocast row and stay manual. */
    return CAbilityModalSpell(ent, msg, call);
}
static void AbilityFrostArmor_Execute(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
    edict_t *target = st.entity;
    uint32_t level = S_SpellLevel(caster, spell->code);
    cstring_t buff = frost_armor_buff(spell->code, level);

    if (!target || !buff || strlen(buff) < 4) {
        fprintf(stderr, "WC3: %.4s has no authored BuffID\n", (cstring_t)&spell->code);
        return;
    }
    {
        heroabilitystatus_t *status = S_SpellApplyTimedStatusFromAbility(
            target, spell->code, level, buff, S_SpellData(spell->code, level, 1));
        /* Frost Armor's TargetArt is authored on its BUfa buff, not AUfa/AUfu. */
        if (status) unit_status_enabletargetart(target, status, "chest");
        /* Preserve the source as the status event owner, including map aliases. */
        if (status) status->data = spell->code;
        /* A positive magical buff: it was unclassified, so an enemy's Abolish Magic left it on. */
        if (status) status->buff_flags |= WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL;
        if (status) unit_status_setmodifier(status, 0, &(wc3_status_modifier_t){
            .type = WC3_STATUS_MOD_ARMOR_FLAT, .policy = WC3_STATUS_MOD_ADD,
            .value = S_SpellData(spell->code, level, 2) });
    }
}

/* A Divine Shield lasts as long as its buff, whose rawcode is the thinker's damage. One that got no buff has 0 there
 * and lasts until the thinker's spawn_time. */
static bool divine_shield_lasts(edict_t *caster, edict_t const *thinker) {
    heroabilitystatus_t const *status = thinker->damage ? unit_findstatus(caster, thinker->damage) : NULL;
    if (!thinker->damage) return G_Time() < thinker->spawn_time;
    return status && (!status->timestamp || status->timestamp > G_Time());
}

/* The thinker of the shield that `code` put on the caster and that is still on; with 0, of anyone's. */
static edict_t *divine_shield_on(edict_t *caster, uint32_t code) {
    if (!caster || !S_UnitInvulnerable(caster)) return NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->think == divine_shield_think && (!code || ent->class_id == code) &&
                  S_SpellChannelOwner(ent) == caster && divine_shield_lasts(caster, ent)) return ent;
    return NULL;
}

/* Fix (#3315): the shield ends with its buff. It ran for its own time, so a script that took BHds away left the unit
 * invulnerable where 1.29.2 lets it be hurt at once (own-buff-recast.j), and the second of two shields took the first
 * one's invulnerability for the unit's own and gave it back for good. */
void divine_shield_think(edict_t *ent) {
    edict_t *caster = S_SpellChannelOwner(ent);

    if (!caster) {
        G_FreeEdict(ent);
        return;
    }
    if (divine_shield_lasts(caster, ent)) return;
    /* Preserve innate/scripted invulnerability; independent status contributors
     * remain authoritative through unit_hasstatusstate after this thinker ends. */
    G_SetUnitFlag(caster, UNIT_FLAG_INVULNERABLE, ent->resources);
    G_InvalidateUnitCommands(caster);
    G_FreeEdict(ent);
}

/* Name=Divine Shield
 * Ubertip="Makes the Paladin invulnerable to damage for <AHds,Dur1> seconds."
 */
static void divine_shield_execute(edict_t *caster, abilityitem_t const *spell) {
    uint32_t level = S_SpellLevel(caster, spell->code);
    float duration = MAX(0.1f, S_SpellDuration(spell->code, level, true));
    cstring_t buff = S_SpellBuffId(spell->code, level);
    edict_t const *other = divine_shield_on(caster, 0);
    edict_t *thinker = S_SpellIdentityThinker(caster, spell->code, NULL);
    heroabilitystatus_t *status;

    if (!thinker) return;
#if BZ_COMPAT_WORKAROUNDS
    /* RoC AbilityData has no BuffID column; the HumanAbilityFunc contract
     * still authors Divine Shield's TargetArt under BHds. Phase Shift has
     * the same missing-column issue in 1.07; its status is Bpsh. */
    if ((!buff || !*buff || !strcmp(buff, "-") || !strcmp(buff, "_")) &&
        spell->code == MAKEFOURCC('A','H','d','s')) buff = "BHds";
    else if ((!buff || !*buff || !strcmp(buff, "-") || !strcmp(buff, "_")) &&
             spell->code == MAKEFOURCC('A','p','s','h')) buff = "Bpsh";
#endif
    thinker->resources = other ? other->resources : G_UnitHasFlag(caster, UNIT_FLAG_INVULNERABLE);
    thinker->spawn_time = G_Time() + (uint32_t)(duration * 1000.0f);
    G_SetUnitFlag(caster, UNIT_FLAG_INVULNERABLE, true);
    thinker->think = divine_shield_think;
    status = buff && strlen(buff) >= 4 ? S_SpellApplyTimedStatus(caster, buff, level, duration) : NULL;
    if (status) unit_status_enabletargetart(caster, status, "origin");
    thinker->damage = status ? status->code : 0;
    G_InvalidateUnitCommands(caster);
}

/* Fix (#3315): 1.29.2 refuses a Divine Shield while the one before is on, by the ability that cast it: a potion's
 * shield leaves the Paladin's own ready. Ours took it every time its cooldown had been reset. */
BZ_ABILITY_PROC(CAbilityDivineShield) {
    uint32_t const code = call && call->item ? call->item->code : 0;
    switch (msg) {
    case A_SPELL_RUNNING:
        return code && divine_shield_on(ent, code);
    case A_VALIDATE:
        return code && !divine_shield_on(ent, code) && CAbilitySimpleSpell(ent, msg, call);
    case A_EXECUTE:
        if (!code) return false;
        divine_shield_execute(ent, call->item);
        return true;
    default:
        return CAbilitySimpleSpell(ent, msg, call);
    }
}

/* Phase Shift is unavailable while the Faerie Dragon's Mana Flare status locks orders. */
BZ_ABILITY_PROC(CAbilityPhaseShift) {
    uint32_t const code = call && call->item ? call->item->code : 0;
    switch (msg) {
    case A_AUTOCAST_ON:
        return ent && ent->unit_state && ent->unit_state->autocast == code;
    case A_AUTOCAST_SET:
        return true;
    case A_DAMAGED:
        /* UnitAbilities.slk selects Apsh as the Faerie Dragon's default
         * autocast. Trigger its ordinary no-target cast when a hit lands. */
        if (ent && code && G_UnitAutocastIsOn(ent, code))
            (void)S_CastNoTargetSpell(ent, code);
        return false;
    default:
        break;
    }
    if (msg == A_VALIDATE && S_ManaFlareActive(ent))
        return false;
    return CAbilityDivineShield(ent, msg, call);
}

/* Name=Bash
 * Ubertip="Gives a chance that an attack will deal bonus damage and stun the target."
 * TODO: no command handler; the attack-resolution path must consume this passive.
 */
/* Name=Invulnerable
 * Ubertip="This unit cannot be damaged."
 */
