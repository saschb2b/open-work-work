#include "units/death_timing.h"

static void authored_death_think(edict_t *unit) {
    if ((int32_t)(G_Time() - unit->unit_state->death_deadline) < 0) return;
    unit->unit_state->death_deadline = 0;
    unit_begin_decay(unit);
}

static void hold_death_frame(edict_t *unit) {
    unit->s.frame = unit->animation->interval[1] - 1;
    unit->aiflags |= AI_HOLD_FRAME;
}

static umove_t authored_death_move = {
    .animation = "death",
    .think = authored_death_think,
    .endfunc = hold_death_frame,
};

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
