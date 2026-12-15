#ifdef BZ_TESTS
/* 1.29.2 shows a timer dialog's time as HH:MM:SS, hours included when they are zero: a probe map with a 90 s and a
 * 3725 s dialog drew "00:00:39" and "01:01:14" in retail, and Sheep Tag 8.0's countdown reads "00:19:29". We drew
 * MM:SS ("19:35", "62:05"). */
#include "test.h"
#include "../g_local.h"

TEST(wc3_timer_dialog_hours, the_time_reads_hours_minutes_and_seconds) {
    gtimer_t timer = {0};
    timerdialog_t const dialog = { .timer = &timer };
    char value[32];

    timer.remaining = 39u * 1000u * TIMER_TICKS_PER_MS;
    G_FormatTimerDialogValue(&dialog, value, sizeof(value));
    T_STREQ(value, "00:00:39");
    timer.remaining = (19u * 60u * 1000u + 29u * 1000u) * TIMER_TICKS_PER_MS;
    G_FormatTimerDialogValue(&dialog, value, sizeof(value));
    T_STREQ(value, "00:19:29");
    timer.remaining = 3674u * 1000u * TIMER_TICKS_PER_MS;
    G_FormatTimerDialogValue(&dialog, value, sizeof(value));
    T_STREQ(value, "01:01:14");
}

#endif
