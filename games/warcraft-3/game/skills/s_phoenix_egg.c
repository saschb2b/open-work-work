/*
 * s_phoenix_egg.c - a Phoenix's turn into its egg and back (Phoenix Morphing, Aphx).
 *
 * 1.29.2's Phoenix does not die (tools/parity/probes/phoenix-egg-times.j, phoenix-egg-data.j and
 * docs/games/warcraft-3/phoenix.md). Whatever takes its last life turns the unit itself into the egg, which hatches into
 * the unit again. Fix (#3077): ours killed it, with its death events, score, experience and bounty, made a second unit the
 * egg and hatched that one into DataA's type, so a script lost its handle with the first death and a killer earned twice.
 */
#include "s_skills.h"
#include "s_form_clip.h"
#include "s_hit_clock.h"
#include "script/region_walk.h"
#include "units/buff_filter.h"

#define PHOENIX_MORPH MAKEFOURCC('A','p','h','x') // rawcode; a map's copies have it as their code

/* 2.5 s and 0.83 s in the stock model: the bird burns up in the air and the egg falls out of it, the egg breaks open. */
static umove_t phoenix_fall = { "morph", NULL, unit_stand, CAbilityPhoenixMorphing };
static umove_t phoenix_rise = { "morph alternate", NULL, unit_stand, CAbilityPhoenixMorphing };

static uint32_t phoenix_ms(phoenix_t const *bird, abilityNumber_t field) {
    return (uint32_t)(MAX(0.0f, S_SpellNumber(bird->ability, field, bird->level)) * 1000.0f + 0.5f);
}

/* Altitude Adjustment Duration (DataC), in seconds: a flyer's way to the ground, before Dur, and up from it. */
static float phoenix_climb(phoenix_t const *bird) { return MAX(0.0f, S_SpellData(bird->ability, bird->level, 3)); }

static bool phoenix_type_flies(uint32_t type) {
    cstring_t const move = G_UnitData(type)->moveTypeName;
    return move && !strcasecmp(move, "fly");
}

/* The egg's type when the unit has one to turn into: a type with a model, on the same side of the line between units and
 * buildings, and not its own. */
static uint32_t phoenix_egg_type(edict_t const *unit, abilityAliasRef_t morph) {
    uint32_t const type = morph.alias ? S_SpellUnitId(morph.alias, MAX(1u, morph.level)) : 0;
    if (!type || type == unit->class_id || G_UnitIsBuilding(type) != G_UnitIsBuilding(unit->class_id)) return 0;
    if (G_UnitUI(type)->modelFile) return type;
    fprintf(stderr, "WC3_PHOENIX: %.4s has no model for %.4s's egg\n", (cstring_t)&type, (cstring_t)&unit->class_id);
    return 0;
}

static bool phoenix_is_there(edict_t *unit, uint32_t serial) {
    return unit->inuse && unit->serial == serial && !G_IsDeferredFree(unit);
}

/* The turn is a cast of the ability, as is the hatching. The order, CHANNEL, CAST and EFFECT come together, inside the call
 * that turns the unit and in the step that hatches it, each with its triggers. False when one of these ended the step. */
static bool phoenix_cast(edict_t *unit) {
    static EVENTTYPE const begins[] = {
        EVENT_PLAYER_UNIT_SPELL_CHANNEL, EVENT_PLAYER_UNIT_SPELL_CAST, EVENT_PLAYER_UNIT_SPELL_EFFECT };
    phoenix_t const *bird = G_GetPhoenix(unit);
    gameEventPointParams_t const cast = { .edict = unit, .value = (int32_t)bird->ability };
    uint32_t const serial = unit->serial, stage = bird->stage;
    G_PublishIssuedImmediateOrder(unit, G_OrderId("phoenixmorph"), unit->s.player, "phoenixmorph");
    G_RunEventsNow();
    FOR_LOOP(i, sizeof(begins) / sizeof(*begins)) {
        if (!phoenix_is_there(unit, serial)) return false;
        S_SpellPublish(cast, begins[i]);
        G_RunEventsNow();
    }
    bird = phoenix_is_there(unit, serial) ? G_GetPhoenix(unit) : NULL;
    return bird && bird->stage == stage && (stage == PHOENIX_TURNS || !M_IsDead(unit));
}

/* The cast is over, in the type it turned the unit into and still under its order. 1.29.2 raises no FINISH for a type that
 * walks out of its egg. False when one of the triggers took the unit or its order. */
static bool phoenix_cast_end(edict_t *unit, uint32_t code, bool finish) {
    gameEventPointParams_t const cast = { .edict = unit, .value = (int32_t)code };
    uint32_t const serial = unit->serial;
    if (finish) S_SpellPublish(cast, EVENT_PLAYER_UNIT_SPELL_FINISH);
    S_SpellPublish(cast, EVENT_PLAYER_UNIT_SPELL_ENDCAST);
    G_RunEventsNow();
    return phoenix_is_there(unit, serial) && !M_IsDead(unit) && G_GetCurrentOrderId(unit) == G_OrderId("phoenixmorph");
}

/* The egg lies on the ground. A bird above closed ground comes down at once on the free spot CreateUnit would give the
 * egg. */
static void phoenix_land(edict_t *unit, uint32_t type) {
    edict_t egg = MAKE(edict_t, .svflags = SVF_MONSTER, .collision = G_UnitCollision(type));
    vec2_t const old = unit->s.origin2;
    vec2_t at;
    egg.data.UnitData = G_UnitData(type);
    if (!G_FindUnitUnstuckPosition(&egg, &old, &at) || (at.x == old.x && at.y == old.y)) return;
    unit->s.origin2 = at;
    if (unit->movement) unit->movement->last_origin = at;
    M_CheckGround(unit);
    gi.LinkEntity(unit);
    G_UnitCrossed(unit, &old);
}

/* It loses its order, its buffs but for a timed life, and its height, which a script reads as 0 at once. The clip has the
 * flight in it: its root climbs while the unit's own height goes to 0 (stone_form_execute). */
static void phoenix_turn(edict_t *unit) {
    phoenix_t *bird = G_GetPhoenix(unit);
    float const climb = phoenix_climb(bird);
    bool const flies = unit->aiflags & AI_FLYING;
    bird->stage = PHOENIX_TURNS;
    bird->at = S_CastTime() + phoenix_ms(bird, ABILITY_NUMBER_DURATION) + (flies ? (uint32_t)(climb * 1000.0f + 0.5f) : 0);
    uint32_t const type = S_SpellUnitId(bird->ability, bird->level);
    order_stop(unit);
    G_RemoveBuffs(unit, &(buffFilter_t){ .sides = WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_NEGATIVE, .aura = true });
    if (flies) {
        phoenix_land(unit, type);
        S_ChangeHeight(unit, 0.0f, 0, climb);
    }
    S_PlayFormClip(unit, &phoenix_fall, false);
    phoenix_cast(unit);
}

/* TODO: 1.29.2 is not measured for an image, a passenger and one a unit has swallowed or a sword holds. They die here, for
 * an egg has to lie on the ground. */
static bool phoenix_is_out(edict_t *unit) {
    return !(unit->aiflags & AI_ILLUSION) && G_UnitIsWorldActive(unit) && !S_CargoTransportForUnit(unit);
}

/* A paused one dies, as does an egg, and a type its ability turns into nothing. A stunned one waits for the end of the
 * stun with no life left. */
bool S_PhoenixTurns(edict_t *unit) {
    phoenix_t *bird = G_GetPhoenix(unit);
    if (bird && bird->stage <= PHOENIX_TURNS) return true;
    if ((bird && bird->stage != PHOENIX_RISES) || !unit->unit_state || G_UnitHasFlag(unit, UNIT_FLAG_PAUSED)) return false;
    abilityAliasRef_t const morph = S_ResolveAbilityAlias(unit, PHOENIX_MORPH);
    if (!phoenix_egg_type(unit, morph) || !phoenix_is_out(unit)) return false;
    bird = G_AddPhoenix(unit);
    *bird = (phoenix_t){ .component = bird->component, .ability = morph.alias, .level = MAX(1u, morph.level),
                         .form = unit->class_id, .stage = PHOENIX_FELL };
    G_SetHealth(unit, 0.0f);
    if (!unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED)) phoenix_turn(unit);
    return true;
}

/* The change of type, with all the new type's life. False when the unit is gone or has died in one of its triggers. */
static bool phoenix_become(edict_t *unit, uint32_t type) {
    uint32_t const serial = unit->serial;
    if (!G_TransformUnitType(unit, type)) {
        fprintf(stderr, "WC3_PHOENIX: %.4s cannot become %.4s\n", (cstring_t)&unit->class_id, (cstring_t)&type);
        G_FreePhoenix(unit); /* no clock is left that would try again each frame */
        return false;
    }
    G_SetHealth(unit, unit->health.max_value);
    G_RunEventsNow(); /* the off orders of what the old type had, under the order that turned it */
    return phoenix_is_there(unit, serial) && !M_IsDead(unit) && G_GetPhoenix(unit);
}

/* The clip that turned it goes on from where it is; the model's other clips are the egg's from here. */
static void phoenix_lay(edict_t *unit) {
    phoenix_t *bird = G_GetPhoenix(unit);
    animation_t const *const clip = unit->currentmove == &phoenix_fall ? unit->animation : NULL;
    uint32_t const frame = unit->s.frame, cast = bird->ability;
    if (!phoenix_become(unit, S_SpellUnitId(cast, bird->level))) return;
    abilityAliasRef_t const own = S_ResolveAbilityAlias(unit, PHOENIX_MORPH);
    bird = G_GetPhoenix(unit);
    if (own.alias) bird->ability = own.alias, bird->level = MAX(1u, own.level);
    bird->stage = PHOENIX_EGG; /* from here a kill is one */
    bird->at += phoenix_ms(bird, ABILITY_NUMBER_HERO_DURATION);
    if (!phoenix_cast_end(unit, cast, true)) return;
    unit_stand(unit); /* which ends the order */
    if (!clip) return;
    S_PlayFormClip(unit, &phoenix_fall, true);
    if (unit->animation == clip) unit->s.frame = frame;
}

static void phoenix_return(edict_t *unit) {
    phoenix_t const *bird = G_GetPhoenix(unit);
    float const climb = phoenix_climb(bird);
    if (!phoenix_become(unit, bird->form)) return;
    memset(unit->phoenix_fire_next_ms, 0, sizeof(unit->phoenix_fire_next_ms));
    if (unit->aiflags & AI_FLYING) S_BeginRise(unit, unit->unitinfo.FlyHeight, 0, climb);
}

/* A type that flies is back at once and keeps the order until Dur is over; one that walks comes only then. */
static void phoenix_hatch(edict_t *unit) {
    phoenix_t *bird = G_GetPhoenix(unit);
    bool const flies = phoenix_type_flies(bird->form);
    bird->stage = flies ? PHOENIX_RISES : PHOENIX_HATCHES;
    bird->at += phoenix_ms(bird, ABILITY_NUMBER_DURATION);
    if (!phoenix_cast(unit)) return;
    if (flies) phoenix_return(unit);
    if (unit->inuse && G_GetPhoenix(unit)) S_PlayFormClip(unit, &phoenix_rise, !flies);
}

/* The order is over, and those given meanwhile begin. */
static void phoenix_end(edict_t *unit, bool finish) {
    uint32_t const waiting = G_UnitQueuedOrderCount(unit), cast = G_GetPhoenix(unit)->ability;
    G_FreePhoenix(unit);
    if (!phoenix_cast_end(unit, cast, finish)) return;
    G_EndCurrentOrder(unit);
    if (waiting) G_UnitIssueHeldOrder(unit, waiting), G_RunEventsNow();
}

void S_PhoenixStep(edict_t *unit) {
    switch ((phoenixStage_t)G_GetPhoenix(unit)->stage) {
    case PHOENIX_FELL: phoenix_turn(unit); break;
    case PHOENIX_TURNS: phoenix_lay(unit); break;
    case PHOENIX_EGG: phoenix_hatch(unit); break;
    case PHOENIX_HATCHES:
        phoenix_return(unit);
        if (!unit->inuse || !G_GetPhoenix(unit)) break;
        unit_stand(unit);
        phoenix_end(unit, false);
        break;
    case PHOENIX_RISES: phoenix_end(unit, true); break;
    case PHOENIX_LAST: break;
    }
}

/* Whether the unit's clock runs: not in a pause, and neither the turn nor the hatching begins in a stun. */
static bool phoenix_runs(edict_t *unit, phoenix_t const *bird) {
    if (bird->stage == PHOENIX_LAST || G_UnitHasFlag(unit, UNIT_FLAG_PAUSED)) return false;
    return (bird->stage != PHOENIX_FELL && bird->stage != PHOENIX_EGG) || !unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED);
}

bool S_PhoenixDeadline(edict_t *unit, uint64_t *remaining) {
    phoenix_t const *bird = G_GetPhoenix(unit);
    if (!bird || bird->stage == PHOENIX_FELL || !phoenix_runs(unit, bird)) return false;
    if (M_IsDead(unit) && bird->stage != PHOENIX_TURNS) return false;
    uint32_t const left = G_Time() - bird->at;
    if (left >= FRAMETIME) return false;
    *remaining = left * TIMER_TICKS_PER_MS;
    return true;
}

/* What the hit clock has not done: the turn after a stun, and the time a pause takes. */
static void phoenix_update(edict_t *unit) {
    phoenix_t *bird = G_GetPhoenix(unit);
    if (M_IsDead(unit) && bird->stage > PHOENIX_TURNS) G_FreePhoenix(unit);
    else if (G_UnitHasFlag(unit, UNIT_FLAG_PAUSED)) bird->at += FRAMETIME;
    else if (phoenix_runs(unit, bird) && (bird->stage == PHOENIX_FELL || (int32_t)(G_Time() - bird->at) >= 0)) S_PhoenixStep(unit);
}

/* A unit that becomes the egg's type has the egg's clips. One that a script made as an egg hatches too, HeroDur after it
 * came, into DataA's type. */
static bool phoenix_egg_made(edict_t *unit, uint32_t code) {
    uint32_t const level = MAX(1u, S_SpellLevel(unit, code));
    phoenix_t *bird;
    if (!code || unit->class_id != S_SpellUnitId(code, level)) return false;
    G_AddUnitAnimationProperties(unit, "alternate", true);
    if (G_GetPhoenix(unit)) return true;
    uint32_t const form = S_SpellDataId(code, level, 1);
    if (!form) return true;
    bird = G_AddPhoenix(unit);
    *bird = (phoenix_t){ .component = bird->component, .ability = code, .level = level, .form = form, .stage = PHOENIX_EGG };
    bird->at = S_CastTime() + phoenix_ms(bird, ABILITY_NUMBER_HERO_DURATION);
    return true;
}

/* An egg whose ability a script takes stays one. */
static void phoenix_egg_stays(edict_t *unit, uint32_t code) {
    phoenix_t const *bird = G_GetPhoenix(unit);
    if (bird && bird->stage == PHOENIX_EGG && bird->ability == code) G_FreePhoenix(unit);
}

BZ_ABILITY_PROC(CAbilityPhoenixMorphing) {
    uint32_t const code = call && call->item ? call->item->code : 0;
    switch (msg) {
    case A_UPDATE:
        if (G_GetPhoenix(ent)) phoenix_update(ent);
        return true;
    case A_UNIT_INIT:
    case A_ENABLE: return phoenix_egg_made(ent, code);
    case A_DISABLE:
        phoenix_egg_stays(ent, code);
        return CAbilityPassive(ent, msg, call);
    default: return CAbilityPassive(ent, msg, call);
    }
}

bool S_PhoenixHolds(edict_t const *unit) {
    phoenix_t const *bird = G_GetPhoenix(unit);
    return bird && (bird->stage == PHOENIX_TURNS || bird->stage == PHOENIX_HATCHES || bird->stage == PHOENIX_RISES);
}

bool G_UnitDied(edict_t const *unit) {
    phoenix_t const *bird = G_GetPhoenix(unit);
    return M_IsDead(unit) && !(bird && bird->stage <= PHOENIX_TURNS);
}
