#include "s_skills.h"

#define HELD_BEAT_MS 1000u // milliseconds; the interval of every held buff but Shadow Strike's

/* PauseUnit stops the clocks of what lies on a unit (#3114, docs/games/warcraft-3/status-effects.md, "A paused unit's
 * buffs"). 1.29.2 (held-buffs.j, held-ticks.j, held-beats.j, held-area.j): every buff, a timed life too, ends later by
 * exactly the pause, and the buffs that hurt their carrier again and again wait with it. Ours ran them all on, so a unit
 * a cinematic paused burned, bled and lost its summon's time. The pause of cargo, mines, training and stuns is another
 * flag and holds nothing. */
bool S_BuffTimeStands(edict_t const *unit) { return G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_PAUSED); }

/* The interval of a buff's damage if it waits for its carrier, else 0. Soul Burn's, Rejuvenation's and the healing items'
 * beats were seen to go on, and next_tick is no beat at all in a Cyclone, a Wind Walk or a Mana Flare. */
static uint32_t held_interval(heroabilitystatus_t const *status) {
    static abilityProc_t const held[] = {
        CAbilityPoisonAttack, CAbilitySlowPoison, CAbilityEntanglingRoots, CAbilityDiseaseCloud, CAbilityParasiteCampaign,
        CAbilityDoom, CAbilityPhoenixFire, CAbilityUnholyFrenzy, CAbilityLiquidFire, CAbilityBallsOfFire,
    };
    uint32_t const code = status->source_ability ? status->source_ability : status->data;
    ability_t const *ability = status->next_tick ? S_AbilityItem(code).ability : NULL;
    if (!ability) return 0;
    if (ability->proc == CAbilityShadowStrike) return S_ShadowStrikeTickMs(code, status->rank);
    FOR_LOOP(i, sizeof(held) / sizeof(*held)) if (ability->proc == held[i]) return HELD_BEAT_MS;
    return 0;
}

/* Where a beat of `ms` stands while its unit is held. A whole interval passes after the unpause, whatever was left of the
 * old one (held-phase.j); only a buff that has not hurt yet, laid during the pause, does so at the unpause. */
static uint32_t held_beat(uint32_t beat, uint32_t ms) {
    return beat <= G_Time() + 1u ? G_Time() + 1u : G_Time() + FRAMETIME + ms;
}

/* Once a frame, before the unit's statuses are swept. An end that is due already stays: some callers end a buff by
 * setting it to now. */
void S_HoldPausedBuffs(edict_t *unit) {
    if (!S_BuffTimeStands(unit) || !unit->unit_state) return;
    FOR_LOOP(i, MAX_UNIT_STATUSES) {
        heroabilitystatus_t *status = unit->unit_state->statuses + i;
        uint32_t const ms = status->level ? held_interval(status) : 0;
        if (!status->level) continue;
        if (status->timestamp > G_Time()) status->timestamp += FRAMETIME;
        if (ms) status->next_tick = held_beat(status->next_tick, ms);
    }
}

/* The same for a burn of one beat per `ms` that an entity of its own deals out: moves its next beat and its end, true
 * while they wait. */
bool S_HoldPausedBurn(edict_t const *target, uint32_t ms, uint32_t *beat, uint32_t *end) {
    if (!S_BuffTimeStands(target)) return false;
    *beat = held_beat(*beat, ms);
    if (end) *end += FRAMETIME;
    return true;
}

/* Repeated area damage leaves a buff on each unit it hits that lasts until its next beat. A paused unit keeps it, so
 * 1.29.2 hits that unit once and not again before the pause is over (held-area.j, held-beats.j). Here every beat hit it.
 * `mark` is that buff: Blizzard's BHbz, or S_PulseMark's. */
bool S_PulseHeld(edict_t *target, uint32_t mark) {
    heroabilitystatus_t const *status = mark && S_BuffTimeStands(target) ? unit_findstatus(target, mark) : NULL;
    return status && status->timestamp > G_Time();
}

/* Immolation, Lightning Shield and Bladestorm leave the carrier's own buff on the units they hit. Here that code means
 * that the unit burns or spins itself, so a victim's is the same code with a small first letter: the private `bEim`. */
#define PULSE_MARK(BUFF) ((BUFF) | 0x20u)

/* Whether `status` is a mark of a pulse of `kind`, held now. The mark keeps the kind in data and its source. */
static bool pulse_mark_held(heroabilitystatus_t const *status, pulseKind_t kind) {
    return status->level && (status->code & 0xFFu) == 'b' && status->data == (uint32_t)kind &&
        status->timestamp > G_Time();
}

/* Marks a unit that `source`'s pulse of `kind` has just hit, with `buff` small, for the `ms` until its next. */
void S_PulseMark(edict_t *target, edict_t *source, uint32_t buff, pulseKind_t kind, uint32_t ms) {
    char code[5] = { 0 };
    uint32_t const mark = PULSE_MARK(buff);
    if (!target->inuse || G_IsDeferredFree(target) || M_IsDead(target)) return;
    memcpy(code, &mark, sizeof(mark));
    heroabilitystatus_t *const status = unit_applystatus(target, &MAKE(status_application_t, .buff = code, .level = 1,
        .duration = (float)ms / 1000.0f, .buff_flags = WC3_STATUS_BUFF_UNDISPELLABLE, .data = kind, .source = source));
    if (status) status->data = kind, status->source = source, status->source_spawn_time = source ? source->spawn_time : 0;
}

/* Does a mark keep `source`'s pulse of `kind` off `target`? A paused unit keeps every mark, so it is hit once and not
 * again before the pause is over. Fix (#3202): a free unit took every source's pulse, and two Demon Hunters burned it
 * twice. 1.29.2 lets one source of a kind hit it until that source's next pulse (pulse-stack.j): two Immolations, an
 * Immolation and a permanent one or a Cloak of Flames, two Lightning Shields or two Bladestorms hit as one. */
bool S_PulseSpares(edict_t *target, edict_t *source, pulseKind_t kind) {
    bool const paused = S_BuffTimeStands(target);
    if (!target->unit_state) return false;
    FOR_LOOP(i, MAX_UNIT_STATUSES) {
        heroabilitystatus_t const *status = target->unit_state->statuses + i;
        if (!pulse_mark_held(status, kind)) continue;
        if (paused || status->source != source || !source || status->source_spawn_time != source->spawn_time)
            return true;
    }
    return false;
}

/* One hit of such a pulse. */
bool S_PulseDamage(edict_t *target, edict_t *source, uint32_t buff, pulseKind_t kind, float damage, uint32_t ms) {
    uint32_t const serial = target->serial;
    if (S_PulseSpares(target, source, kind) || !S_SpellDamage(target, source, damage)) return false;
    if (target->serial == serial) S_PulseMark(target, source, buff, kind, ms);
    return true;
}

/* GetUnitAbilityLevel answers 1 on a victim for the carrier's buff (held-beats.j). */
bool S_UnitHasPulseMark(edict_t const *unit, uint32_t buff) { return S_UnitHasStatus(unit, PULSE_MARK(buff)); }
