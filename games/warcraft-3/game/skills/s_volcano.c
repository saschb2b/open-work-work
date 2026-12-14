#include "s_skills.h"

/* Volcano's rocks (#1833, docs/games/warcraft-3/volcano.md). Every DataC seconds for DataB waves the volcano throws a
 * centre rock and DataA rings of rocks; each rock is its own small blast where it lands. 1.29.2 measured
 * (tools/parity/probes/volcano-grid.j, volcano-grid4.j; grids of Footmen, collision 31): */
#define VOLCANO_ROCK_FULL 70.0f // map units, plus the target's collision; DataE edge, 101 from a Footman's centre
#define VOLCANO_ROCK_HALF 140.0f // map units, plus the target's collision; DataE x DataF edge, 171 from a Footman's
#define VOLCANO_RING_REACH 0.87f // fraction of Area; the outer ring's mean distance, 435 of 500 (rings at 145/290/435)
#define VOLCANO_RING_JITTER 30.0f // map units; a rock's spread about its ring, 117..179 seen about 150
#define VOLCANO_CENTRE_JITTER 25.0f // map units; the centre rock's distance from the point, 8..25 seen
#define VOLCANO_ANGLE_JITTER 0.3f // radians; a rock's spread about its even place on the ring
#define VOLCANO_LAUNCH_FIRST_MS 900u // milliseconds after a wave starts; its first rock leaves (0.93 s seen)
#define VOLCANO_LAUNCH_SPREAD_MS 1750u // milliseconds; launches spread evenly over this, 0.93..2.67 s seen
#define VOLCANO_MAX_RINGS 8u // rings; bounds a malformed DataA, each ring is a few rock thinkers

static void volcano_rock_impact(edict_t *rock) {
    vec2_t const point = rock->s.origin2;
    G_SpawnAbilityEffectAtPoint(rock->class_id, WC3_EFFECT_SPECIAL, 0, &point, true);
    if (!G_StartProjectileDeathPresentation(rock)) G_FreeEdict(rock);
}
static umove_t volcano_rock_move = { "birth", NULL, volcano_rock_impact };

/* The cast's own sequence (saved in the wave thinker's variation): where and when its rocks land. */
static uint32_t volcano_random(uint32_t *state) {
    uint32_t x = *state ? *state : 0x6d2b79f5u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return *state = x;
}
static float volcano_unit(uint32_t *state) { return (float)volcano_random(state) / (float)UINT32_MAX; }

/* Rocks a wave throws on ring `ring` (0 the centre) of `rings` (DataA). */
static uint32_t volcano_ring_rocks(uint32_t ring, uint32_t rings) {
    static uint32_t const stock[] = { 1, 5, 6, 10 }; // rocks; 1.29.2 at DataA 3, the most seen per ring in five waves
    if (rings == 3) return stock[ring];
    /* TODO(#2152): rocks per ring at another DataA are not measured; scale the stock outer ring's 10 with the ring's
     * distance, one rock at the centre. At DataA 3 this would give 1/3/7/10, not the 1/5/6/10 measured. */
    return ring ? MAX(1u, (uint32_t)(10.0f * ring / rings + 0.5f)) : 1u;
}

static float volcano_missile_speed(uint32_t code, uint32_t rank) {
    uint32_t const effect = G_AbilityEffectCode(code, rank);
    cstring_t text = S_SpellString(code, "Missilespeed", 0);
    if ((!text || !*text) && effect) text = S_SpellString(effect, "Missilespeed", 0);
    return text ? (float)atof(text) : 0.0f;
}

/* The rock's missile, presentation only: the rock thinker lands it on its own clock. */
static void volcano_rock_missile(edict_t *rock, edict_t *caster, vec2_t const *from, float speed) {
    uint32_t const effect = G_AbilityEffectCode(rock->class_id, rock->damage);
    cstring_t art = G_AbilityEffectArt(rock->class_id, WC3_EFFECT_MISSILE, 0);
    edict_t *missile;
    channel_t *flight;
    if ((!art || !*art) && effect) art = G_AbilityEffectArt(effect, WC3_EFFECT_MISSILE, 0);
    if (!caster || !art || !*art || speed <= 0.0f) return;
    if (!(missile = S_SpellIdentityThinker(caster, rock->class_id, NULL))) return;
    if (!(missile->s.model = G_RegisterModel(art))) { G_FreeEdict(missile); return; }
    missile->s.player = caster->s.player;
    missile->s.origin2 = *from;
    missile->s.origin = (vec3_t){ from->x, from->y, CM_GetHeightAtPoint(from->x, from->y) + 180.0f };
    missile->facing = atan2f(rock->s.origin2.y - from->y, rock->s.origin2.x - from->x);
    G_InheritUnitTeamColor(missile, caster);
    missile->velocity = speed / 1000.0f;
    flight = G_GetChannel(missile);
    flight->origin = rock->s.origin2;
    missile->aiflags |= AI_PROJECTILE_FIXED_TARGET;
    missile->movetype = MOVETYPE_FLYMISSILE;
    missile->currentmove = &volcano_rock_move;
    G_StartProjectilePresentation(missile);
}

/* Living ground/structure units in the blast, including spell-immune: 1.29.2 hit them as hard as any Footman. */
static bool volcano_hits(edict_t *caster, edict_t *target, float radius, vec2_t const *origin) {
    if (!target || target == caster || !S_SpellIsAliveTarget(target)) return false;
    if (!S_SpellInArea(target, origin, radius)) return false;
    if (G_UnitTargetType(target) == TARG_AIR) return false;
    return G_UnitTargetType(target) == TARG_GROUND || G_UnitTargetType(target) == TARG_STRUCTURE;
}

/* Gate on targtype before G_IsDestructable: thinkers have class_id set but no DestructableData pointer. */
static bool volcano_hits_destructable(edict_t *target, float radius, vec2_t const *origin) {
    if (!target || !target->inuse) return false;
    if (target->targtype != TARG_TREE && target->targtype != TARG_DEBRIS) return false;
    if (!G_IsDestructable(target) || G_GetDestructable(target)->dead) return false;
    return Vector2_distance(&target->s.origin2, origin) <= radius;
}

/* A rock lands: DataE within VOLCANO_ROCK_FULL, DataE x DataF out to VOLCANO_ROCK_HALF, DataD times that on a
 * building, and the stun. A unit already carrying BuffID's second buff (BNva) takes nothing, so it takes one rock a
 * wave: the rock that hits it gives it that buff for DataC (1.29.2 ended it 4.95-5.0 s after the hit for most units;
 * renewing it with every rock that reaches a unit spared about half the units of each later wave, far more than
 * 1.29.2 did). */
static void volcano_rock_land(edict_t *rock) {
    edict_t *caster = rock->owner;
    uint32_t const code = rock->class_id, level = rock->damage;
    vec2_t const point = rock->s.origin2;
    float const full = S_SpellData(code, level, 5), half = full * S_SpellData(code, level, 6);
    float const factor = S_SpellData(code, level, 4), guard_s = S_SpellData(code, level, 3);
    cstring_t const guard = S_SpellBuffToken(S_SpellBuffId(code, level), 1);
    if (caster && caster->inuse) FILTER_EDICTS(target, volcano_hits(caster, target, VOLCANO_ROCK_HALF, &point)) {
        if (!guard || !unit_findstatus(target, FS_SLKKey(guard))) {
            float const dmg = (S_SpellInArea(target, &point, VOLCANO_ROCK_FULL) ? full : half) *
                              (G_UnitIsStructure(target) ? factor : 1.0f);
            /* Fix (#1833): spell damage that pierces immunity; 1.29.2 dealt the Archmage 70 of 100 (Spells on Hero
             * 0.70) and the spell-immune Footman the full 100. Raw T_Damage gave the Hero 100. */
            S_SpellDamageUltimate(target, caster, dmg, false);
            if (!M_IsDead(target) && !G_UnitIsStructure(target))
                S_SpellApplyStun(target, S_SpellResistantDuration(code, level, target));
            if (guard && !M_IsDead(target)) S_SpellApplyTimedStatus(target, guard, level, guard_s);
        }
    }
    FILTER_EDICTS(target, volcano_hits_destructable(target, VOLCANO_ROCK_HALF, &point))
        G_DestructableApplyDamage(target, caster, Vector2_distance(&target->s.origin2, &point) <= VOLCANO_ROCK_FULL ? full : half);
    G_FreeEdict(rock);
}

/* A rock leaves the volcano at its launch time, unless the channel ended first; it lands after its flight. */
void volcano_rock_launch(edict_t *rock) {
    edict_t *wave = rock->goalentity;
    float speed;
    if (G_Time() < rock->freetime) return;
    if (!wave || !wave->inuse || wave->serial != rock->resources || wave->think != volcano_think) {
        G_FreeEdict(rock);
        return;
    }
    speed = volcano_missile_speed(rock->class_id, rock->damage);
    volcano_rock_missile(rock, rock->owner, &wave->s.origin2, speed);
    rock->freetime = G_Time() + (speed > 0.0f ? (uint32_t)(Vector2_distance(&wave->s.origin2, &rock->s.origin2) /
                                                           speed * 1000.0f) : 0u);
    rock->goalentity = NULL;
    rock->think = volcano_rock_land_wait;
}

/* Lands the rock once its flight is over. */
void volcano_rock_land_wait(edict_t *rock) {
    if (G_Time() >= rock->freetime) volcano_rock_land(rock);
}

/* One wave: a centre rock and DataA rings about the point, each rock on its own launch time. */
static void volcano_wave(edict_t *wave, edict_t *caster, uint32_t level) {
    uint32_t const rings = MIN((uint32_t)MAX(0.0f, S_SpellData(wave->class_id, level, 1)), VOLCANO_MAX_RINGS);
    float const step = rings ? wave->collision * VOLCANO_RING_REACH / (float)rings : 0.0f;
    for (uint32_t ring = 0; ring <= rings; ring++) {
        uint32_t const count = volcano_ring_rocks(ring, rings);
        float const offset = 2.0f * (float)M_PI * volcano_unit(&wave->variation);
        FOR_LOOP(i, count) {
            float const a = offset + 2.0f * (float)M_PI * (float)i / (float)count +
                            VOLCANO_ANGLE_JITTER * (2.0f * volcano_unit(&wave->variation) - 1.0f);
            float const dist = ring ? step * (float)ring + VOLCANO_RING_JITTER * (2.0f * volcano_unit(&wave->variation) - 1.0f)
                                    : VOLCANO_CENTRE_JITTER * volcano_unit(&wave->variation);
            edict_t *rock = S_SpellIdentityThinker(caster, wave->class_id, wave);
            if (!rock) return;
            rock->s.origin2 = (vec2_t){ wave->s.origin2.x + cosf(a) * dist, wave->s.origin2.y + sinf(a) * dist };
            rock->damage = level;
            rock->resources = wave->serial;
            rock->freetime = G_Time() + VOLCANO_LAUNCH_FIRST_MS +
                             (uint32_t)(VOLCANO_LAUNCH_SPREAD_MS * volcano_unit(&wave->variation));
            rock->svflags |= SVF_NOCLIENT;
            rock->think = volcano_rock_launch;
        }
    }
}

/* The doodad can be removed by JASS while the cast remains active. An
 * edict slot may subsequently be reused, so pointer identity alone is unsafe.
 * The channel's target incarnation survives save/load alongside goalentity. */
static edict_t *volcano_owned_doodad(edict_t *ent) {
    channel_t *channel = G_GetChannel(ent);
    edict_t *doodad = ent ? ent->goalentity : NULL;
    /* UnitID=Volc is a decoration destructable. Do not restrict this owned
     * reference to the tree/debris target categories used by wave damage. */
    return channel && doodad && doodad->inuse &&
        doodad->spawn_time == channel->target_spawn_time &&
        G_IsDestructable(doodad) ? doodad : NULL;
}

static void volcano_finish(edict_t *ent) {
    edict_t *doodad = volcano_owned_doodad(ent);
    S_SpellEndAreaPresentation(ent);
    if (doodad) G_FreeEdict(doodad);
    ent->goalentity = NULL;
    G_GetChannel(ent)->target_spawn_time = 0;
    S_SpellEndChannel(ent);
}

void volcano_think(edict_t *ent) {
    uint32_t const now = G_Time();
    if (!S_SpellChannelActive(ent)) { volcano_finish(ent); return; }
    if (ent->freetime && now < ent->freetime) return;
    /* Fix (#1833): the channel lasts DataB x DataC after EFFECT, one interval past the last wave's start, so that
     * wave's rocks land (1.29.2 FINISH at 40.67 s for EFFECT 0.67, 8 x 5 s). It ended at the last wave's start. */
    if (!ent->resources) { volcano_finish(ent); return; }
    volcano_wave(ent, ent->owner, S_SpellLevel(ent->owner, ent->class_id));
    ent->resources--;
    ent->freetime = now + (uint32_t)(MAX(0.1f, ent->wait) * 1000.0f);
}

/* Name=Volcano
 * AbilityMetaData: DataA Rock Ring Count, DataB waves, DataC interval, DataD building factor, DataE a rock's full
 * damage, DataF its half-damage factor, UnitID the volcano doodad. Dur/HeroDur are the rock's stun; BuffID's second
 * buff (BNva) guards a unit for DataC after a rock hit it. The channel lasts DataB x DataC.
 */
BZ_SIMPLE_SPELL_PROC(AbilityVolcano) {
    uint32_t level = S_SpellLevel(caster, spell->code);
    uint32_t unit_id = S_SpellUnitId(spell->code, level);
    edict_t *thinker = S_SpellChannelThinker(caster, spell->code);

    thinker->s.origin2 = st.point;
    thinker->s.origin.x = st.point.x;
    thinker->s.origin.y = st.point.y;
    thinker->collision = S_SpellNumber(spell->code, ABILITY_NUMBER_AREA, level);
    thinker->resources = (uint32_t)MAX(1.0f, S_SpellData(spell->code, level, 2)); /* DataB waves */
    thinker->wait = MAX(0.1f, S_SpellData(spell->code, level, 3)); /* DataC wave interval */
    if (unit_id) {
        edict_t *doodad = G_CreateDestructable(unit_id, st.point.x, st.point.y,
                                               CM_GetHeightAtPoint(st.point.x, st.point.y), 0, 1, 0);
        if (doodad) {
            thinker->goalentity = doodad;
            G_GetChannel(thinker)->target_spawn_time = doodad->spawn_time;
            /* Volc's Birth sequence raises the volcano from below ground. The
             * generic destructable spawn starts at Stand, where the model's
             * geometry is already displaced upward and misses the terrain. */
            G_DestructableStartAliveAnimation(doodad, true);
        }
        else fprintf(stderr, "WC3 Volcano: failed to spawn UnitID %.4s\n", (cstring_t)&unit_id);
    }
    thinker->variation = caster->spawn_time ^ (uint32_t)st.point.x ^
                         ((uint32_t)st.point.y << 16);
    (void)S_SpellBeginAreaPresentation(thinker, spell->code, level, &st.point);
    thinker->think = volcano_think;
    volcano_think(thinker); /* the first wave's rocks leave from VOLCANO_LAUNCH_FIRST_MS after EFFECT */
}
