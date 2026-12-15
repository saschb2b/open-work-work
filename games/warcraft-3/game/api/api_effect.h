#include "games/warcraft-3/common/effect_rotation.h"
#include "jass/jass.h"
#include "script/effect_handle.h"

uint32_t AddWeatherEffect(jass_t *j) {
    box2_t const *where = jass_checkhandle(j, 1, "rect");
    uint32_t effectID = (uint32_t)jass_checkinteger(j, 2);
    gweather_t *effect = G_WeatherAdd(where, effectID, false);
    return effect ? jass_pushlighthandle(j, effect, "weathereffect")
                  : jass_pushnullhandle(j, "weathereffect");
}
uint32_t RemoveWeatherEffect(jass_t *j) {
    gweather_t *whichEffect = jass_checkhandle(j, 1, "weathereffect");
    G_WeatherRemove(whichEffect);
    return 0;
}
uint32_t EnableWeatherEffect(jass_t *j) {
    gweather_t *whichEffect = jass_checkhandle(j, 1, "weathereffect");
    bool enable = jass_checkboolean(j, 2);
    G_WeatherEnable(whichEffect, enable);
    return 0;
}

static bool JassEffectType(jass_t *j, int32_t arg, wc3EffectType_t *out) {
    uint32_t *type = jass_checkhandle(j, arg, "effecttype");
    if (!type || *type > WC3_EFFECT_LIGHTNING) return false;
    *out = (wc3EffectType_t)*type;
    return true;
}

static uint32_t JassPushEffect(jass_t *j, edict_t *effect) {
    scriptEffect_t *handle = effect ? G_NewEffectHandle(effect) : NULL;
    return handle ? jass_pushlighthandle(j, handle, "effect") : jass_pushnullhandle(j, "effect");
}

static uint32_t JassAbilityStringId(cstring_t ability) {
    uint32_t id = 0;
    if (ability && strlen(ability) >= 4) memcpy(&id, ability, 4);
    return id;
}

/* Both JASS point constructors start at GetLocationZ. Other art can use the ground under water. */
static uint32_t JassPointEffect(jass_t *j, cstring_t model, vec2_t const *point) {
    edict_t *effect = point ? G_SpawnModelEffect(model, point, NULL, NULL, false) : NULL;
    if (effect) effect->s.origin.z = CM_W3LocationHeight(point);
    return JassPushEffect(j, effect);
}

uint32_t AddSpecialEffect(jass_t *j) {
    cstring_t modelName = jass_checkstring(j, 1);
    vec2_t where = { jass_checknumber(j, 2), jass_checknumber(j, 3) };
    return JassPointEffect(j, modelName, &where);
}
uint32_t AddSpecialEffectLoc(jass_t *j) {
    cstring_t modelName = jass_checkstring(j, 1);
    vec2_t const *where = jass_checkhandle(j, 2, "location");
    return JassPointEffect(j, modelName, where);
}
uint32_t AddSpecialEffectTarget(jass_t *j) {
    cstring_t modelName = jass_checkstring(j, 1);
    edict_t *targetWidget = jass_checkhandle(j, 2, "widget");
    cstring_t attachPointName = jass_checkstring(j, 3);
    return JassPushEffect(j, targetWidget
        ? G_SpawnModelEffect(modelName, NULL, targetWidget, attachPointName, false)
        : NULL);
}
static scriptEffect_t *JassEffectHandle(jass_t *j) {
    handle_t value = jass_checkhandle(j, 1, "effect");
    return G_EffectHandleIndex(value, NULL) ? value : NULL;
}

uint32_t DestroyEffect(jass_t *j) {
    G_DestroyScriptEffect(JassEffectHandle(j));
    return 0;
}
uint32_t AddSpellEffect(jass_t *j) {
    cstring_t abilityString = jass_checkstring(j, 1);
    wc3EffectType_t type;
    vec2_t where = { jass_checknumber(j, 3), jass_checknumber(j, 4) };
    uint32_t abilityId = JassAbilityStringId(abilityString);
    if (!abilityId || !JassEffectType(j, 2, &type)) return jass_pushnullhandle(j, "effect");
    return JassPushEffect(j, G_SpawnAbilityEffectAtPoint(abilityId, type, 0, &where, false));
}
uint32_t AddSpellEffectLoc(jass_t *j) {
    cstring_t abilityString = jass_checkstring(j, 1);
    wc3EffectType_t type;
    vec2_t const *where = jass_checkhandle(j, 3, "location");
    uint32_t abilityId = JassAbilityStringId(abilityString);
    if (!abilityId || !where || !JassEffectType(j, 2, &type)) return jass_pushnullhandle(j, "effect");
    return JassPushEffect(j, G_SpawnAbilityEffectAtPoint(abilityId, type, 0, where, false));
}
uint32_t AddSpellEffectById(jass_t *j) {
    uint32_t abilityId = (uint32_t)jass_checkinteger(j, 1);
    wc3EffectType_t type;
    vec2_t where = { jass_checknumber(j, 3), jass_checknumber(j, 4) };
    if (!abilityId || !JassEffectType(j, 2, &type)) return jass_pushnullhandle(j, "effect");
    return JassPushEffect(j, G_SpawnAbilityEffectAtPoint(abilityId, type, 0, &where, false));
}
uint32_t AddSpellEffectByIdLoc(jass_t *j) {
    uint32_t abilityId = (uint32_t)jass_checkinteger(j, 1);
    wc3EffectType_t type;
    vec2_t const *where = jass_checkhandle(j, 3, "location");
    if (!abilityId || !where || !JassEffectType(j, 2, &type)) return jass_pushnullhandle(j, "effect");
    return JassPushEffect(j, G_SpawnAbilityEffectAtPoint(abilityId, type, 0, where, false));
}
uint32_t AddSpellEffectTarget(jass_t *j) {
    cstring_t abilityString = jass_checkstring(j, 1);
    wc3EffectType_t type;
    edict_t *targetWidget = jass_checkhandle(j, 3, "widget");
    cstring_t attachPoint = jass_checkstring(j, 4);
    uint32_t abilityId = JassAbilityStringId(abilityString);
    if (!abilityId || !targetWidget || !JassEffectType(j, 2, &type)) return jass_pushnullhandle(j, "effect");
    return JassPushEffect(j, G_SpawnAbilityEffectTarget(abilityId, type, 0, targetWidget, attachPoint, false));
}
uint32_t AddSpellEffectTargetById(jass_t *j) {
    uint32_t abilityId = (uint32_t)jass_checkinteger(j, 1);
    wc3EffectType_t type;
    edict_t *targetWidget = jass_checkhandle(j, 3, "widget");
    cstring_t attachPoint = jass_checkstring(j, 4);
    if (!abilityId || !targetWidget || !JassEffectType(j, 2, &type)) return jass_pushnullhandle(j, "effect");
    return JassPushEffect(j, G_SpawnAbilityEffectTarget(abilityId, type, 0, targetWidget, attachPoint, false));
}
uint32_t GetAbilityEffect(jass_t *j) {
    cstring_t abilityString = jass_checkstring(j, 1);
    wc3EffectType_t type;
    int32_t index = jass_checkinteger(j, 3);
    uint32_t abilityId = JassAbilityStringId(abilityString);
    if (!abilityId || !JassEffectType(j, 2, &type)) return jass_pushstring(j, "");
    return jass_pushstring(j, G_AbilityEffectString(abilityId, type, index));
}
uint32_t GetAbilityEffectById(jass_t *j) {
    uint32_t abilityId = (uint32_t)jass_checkinteger(j, 1);
    wc3EffectType_t type;
    int32_t index = jass_checkinteger(j, 3);
    if (!abilityId || !JassEffectType(j, 2, &type)) return jass_pushstring(j, "");
    return jass_pushstring(j, G_AbilityEffectString(abilityId, type, index));
}
/* Special-effect transforms update the effect edict. Effects attached to a widget keep following it. */
static edict_t *JassCheckEffect(jass_t *j) { return G_EffectArt(JassEffectHandle(j)); }
static void JassMoveEffect(edict_t *effect, float x, float y, float z) {
    effect->s.origin = (vec3_t){ x, y, z };
    effect->s.origin2 = (vec2_t){ x, y };
}
uint32_t BlzSetSpecialEffectPosition(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    if (effect) JassMoveEffect(effect, jass_checknumber(j, 2), jass_checknumber(j, 3), jass_checknumber(j, 4));
    return 0;
}
uint32_t BlzSetSpecialEffectPositionLoc(jass_t *j) {
    scriptEffect_t *handle = JassEffectHandle(j);
    edict_t *effect = G_EffectArt(handle);
    vec2_t const *location = jass_checkhandle(j, 2, "location");
    if (effect && location) JassMoveEffect(effect, location->x, location->y, handle->creation.z);
    return 0;
}
static uint32_t JassEffectAxis(jass_t *j, unsigned axis) {
    scriptEffect_t *handle = JassEffectHandle(j);
    edict_t *effect = G_EffectArt(handle);
    if (!effect) return 0;
    vec3_t const p = handle->creation;
    float const v = jass_checknumber(j, 2);
    JassMoveEffect(effect, axis == 0 ? v : p.x, axis == 1 ? v : p.y, axis == 2 ? v : p.z);
    return 0;
}
uint32_t BlzSetSpecialEffectX(jass_t *j) { return JassEffectAxis(j, 0); }
uint32_t BlzSetSpecialEffectY(jass_t *j) { return JassEffectAxis(j, 1); }
uint32_t BlzSetSpecialEffectZ(jass_t *j) { return JassEffectAxis(j, 2); }
/* In 1.29.2, Height is an absolute Z (#1995). */
uint32_t BlzSetSpecialEffectHeight(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    if (effect) effect->s.origin.z = jass_checknumber(j, 2);
    return 0;
}
uint32_t BlzGetLocalSpecialEffectX(jass_t *j) { return jass_pushnumber(j, G_EffectPosition(JassEffectHandle(j)).x); }
uint32_t BlzGetLocalSpecialEffectY(jass_t *j) { return jass_pushnumber(j, G_EffectPosition(JassEffectHandle(j)).y); }
uint32_t BlzGetLocalSpecialEffectZ(jass_t *j) { return jass_pushnumber(j, G_EffectPosition(JassEffectHandle(j)).z); }
uint32_t BlzSetSpecialEffectScale(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    if (effect) effect->s.scale = jass_checknumber(j, 2);
    return 0;
}
/* Named attachments take their transform from the parent socket. */
static edict_t *JassPointArt(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    if (!G_UnitHasFlag(effect, UNIT_FLAG_SPECIAL_EFFECT) || effect->goalentity) return NULL;
    return effect->s.flags & EF_NAMED_ATTACHMENT ? NULL : effect;
}
uint32_t BlzSetSpecialEffectYaw(jass_t *j) {
    edict_t *effect = JassPointArt(j);
    if (effect)
        effect->s.hover_value = (effect->s.hover_value & 0xffff0000u) | W3_EffectTurn(jass_checknumber(j, 2));
    return 0;
}
uint32_t BlzSetSpecialEffectPitch(jass_t *j) {
    edict_t *effect = JassPointArt(j);
    if (effect)
        effect->s.hover_value = (effect->s.hover_value & 0xffffu) | W3_EffectTilt(0, jass_checknumber(j, 2));
    return 0;
}
uint32_t BlzSetSpecialEffectRoll(jass_t *j) {
    edict_t *effect = JassPointArt(j);
    if (effect) effect->facing = jass_checknumber(j, 2);
    return 0;
}
uint32_t BlzSetSpecialEffectOrientation(jass_t *j) {
    edict_t *effect = JassPointArt(j);
    if (effect) {
        effect->s.hover_value = W3_EffectTilt(jass_checknumber(j, 2), jass_checknumber(j, 3));
        effect->facing = jass_checknumber(j, 4);
    }
    return 0;
}
uint32_t BlzSetSpecialEffectTimeScale(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    if (effect) effect->animation_speed = MAX(0.0f, jass_checknumber(j, 2));
    return 0;
}
/* 1.29.2 seeks in seconds within the active sequence even at zero speed (#1999).
 * Keep the frame inside the half-open MDX interval so the next tick won't reset it. */
uint32_t BlzSetSpecialEffectTime(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    double const ms = 1000.0 * jass_checknumber(j, 2);
    if (!effect || !effect->animation) return 0;
    uint32_t const start = effect->animation->interval[0], end = effect->animation->interval[1];
    if (end > start)
        effect->s.frame = start + (uint32_t)fmin(end - start - 1, fmax(0.0, ms));
    return 0;
}
static void JassTintEffect(edict_t *effect, int32_t r, int32_t g, int32_t b, int32_t a) {
    effect->vertex_color = MAKE(color32_t, BZ_CLAMP_U8(r), BZ_CLAMP_U8(g), BZ_CLAMP_U8(b), BZ_CLAMP_U8(a));
    G_SetUnitFlag(effect, UNIT_FLAG_VERTEX_COLOR_SET, true);
}
uint32_t BlzSetSpecialEffectColor(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    if (effect) {
        uint8_t const alpha = G_UnitHasFlag(effect, UNIT_FLAG_VERTEX_COLOR_SET) ? effect->vertex_color.a : 255;
        JassTintEffect(effect, jass_checkinteger(j, 2), jass_checkinteger(j, 3), jass_checkinteger(j, 4), alpha);
    }
    return 0;
}
uint32_t BlzSetSpecialEffectAlpha(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    if (effect) {
        color32_t const c = G_UnitHasFlag(effect, UNIT_FLAG_VERTEX_COLOR_SET) ? effect->vertex_color : COLOR32_WHITE;
        JassTintEffect(effect, c.r, c.g, c.b, jass_checkinteger(j, 2));
    }
    return 0;
}
uint32_t BlzSetSpecialEffectColorByPlayer(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    player_t *player = jass_checkhandle(j, 2, "player");
    if (effect && player) G_SetEntityTeamColor(&effect->s, G_PlayerTeamColor(player->number));
    return 0;
}
/* animtype order of common.j's ANIM_TYPE_* constants. */
static cstring_t const jass_anim_types[] = {
    "birth",
    "death",
    "decay",
    "dissipate",
    "stand",
    "walk",
    "attack",
    "morph",
    "sleep",
    "spell",
    "portrait",
};
uint32_t BlzPlaySpecialEffect(jass_t *j) {
    edict_t *effect = JassCheckEffect(j);
    uint32_t const *anim = jass_checkhandle(j, 2, "animtype");
    if (effect && anim && *anim < sizeof(jass_anim_types) / sizeof(*jass_anim_types))
        G_SetUnitAnimation(effect, jass_anim_types[*anim]);
    return 0;
}
