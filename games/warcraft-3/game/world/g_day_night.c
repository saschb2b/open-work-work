#include "g_local.h"

/* Gameplay changes phase 0.01 game hours past each authored boundary on the running 1.29.2 clock (#2347). */
#define DAY_NIGHT_OFFSET 0.01f

void G_SetTimeOfDayScale(float scale) {
    /* Retail ignores a zero request. SuspendTimeOfDay owns the clock's pause (#2346). */
    if (scale != 0.0f && isfinite(scale))
        level.timeofday.scale = scale;
}

float G_GetTimeOfDayScale(void) {
    return level.timeofday.scale != 0.0f ? level.timeofday.scale : 1.0f;
}

static bool is_day(float hour, float offset) {
    float const dawn = game.constants.dawnTimeGameHours, dusk = game.constants.duskTimeGameHours;
    return hour >= dawn + offset && hour < dusk + offset;
}

void G_AdvanceDayNight(float before) {
    /* A scripted jump into either boundary window keeps its chosen phase as the clock leaves that window. */
    if (!level.timeofday.advanced)
        level.timeofday.advanced = is_day(before, 0) == is_day(before, DAY_NIGHT_OFFSET);
}

bool G_IsNight(void) {
    bool const advanced = level.timeofday.advanced && !level.timeofday.pending_valid && !G_IsFalseTimeOfDay();
    return !is_day(G_GetTimeOfDay(), advanced ? DAY_NIGHT_OFFSET : 0);
}
