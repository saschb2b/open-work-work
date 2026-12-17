#include "units/death_timing.h"
#include "skills/s_skills.h"

static void authored_death_think(edict_t *unit) {
    if ((int32_t)(G_Time() - unit->unit_state->death_deadline) < 0) return;
    unit->unit_state->death_deadline = 0;
    unit_begin_decay(unit);
}

static void hold_death_frame(edict_t *unit) {
    if (unit->animation && unit->animation->interval[1] > unit->animation->interval[0])
        unit->s.frame = unit->animation->interval[1] - 1;
    unit->aiflags |= AI_HOLD_FRAME;
}

static umove_t authored_death_move = {
    .animation = "death",
    .think = authored_death_think,
    .endfunc = hold_death_frame,
};

bool G_UnitLacksDeathClip(edict_t const *unit) {
    return unit && G_ModelHasAnimations(unit->s.model) && !G_GetUnitAnimation((edict_t *)unit, "death");
}

/* Stop every looping entity/passive sound and clear retained combat/order
 * targets when a unit dies so dead units cannot keep attacking or looping
 * movement/ability sounds during corpse decay (#2798, #2803). */
void G_UnitDeathClearActiveState(edict_t *unit) {
    if (!unit) return;
    unit->s.sound = 0;
    unit->s.flags &= ~EF_FRAME_CLOCK;
    unit->goalentity = NULL;
    if (unit->orders) {
        unit->orders->attackmove_waypoint = NULL;
        unit->orders->patrol_a = unit->orders->patrol_b = unit->orders->patrol_target = NULL;
        unit->orders->follow_target = NULL;
        unit->orders->follow_target_spawn_time = 0;
        unit->orders->patrol_resume_pending = false;
        unit->orders->holding_position = false;
        unit->orders->attack_ordered = false;
        unit->orders->acquire_held = false;
        unit->orders->explicit_allied_attack = false;
        unit->orders->chase_unreachable_since = 0;
    }
    if (unit->unit_state) {
        unit->unit_state->attack_hit_time = 0;
        unit->unit_state->attack_cooldown_end_time = 0;
        unit->unit_state->attack_backswing_end_time = 0;
        unit->unit_state->attack_target_spawn_time = 0;
    }
    S_ClearDeadUnitPassiveEffects(unit);
}

void G_StartAuthoredUnitDeath(edict_t *unit) {
    UnitData_t const *data = unit->data.UnitData;
    if (!data || !data->id || !isfinite(data->death) || data->death < 0.0f ||
        G_UnitIsHero(unit) || unit->summon_ability || (unit->aiflags & AI_ILLUSION)) return;

    uint32_t const duration = (uint32_t)MIN(round((double)data->death * 1000.0), (double)INT32_MAX);
    uint32_t const start = level.timer_at ? level.timer_at : G_Time();
    unit->unit_state->death_deadline = start + duration;
    /* The regular Death move already selected the clip and its starting frame. */
    unit->currentmove = &authored_death_move;
}

bool G_UnitHasAuthoredDeath(edict_t const *unit) {
    return unit->currentmove == &authored_death_move;
}
