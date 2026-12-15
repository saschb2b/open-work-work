#ifndef G_TIMER_H
#define G_TIMER_H

#include <stdbool.h>

struct gtimer_s;
struct gtimerdialog_s;
float G_TimerElapsed(struct gtimer_s const *timer, bool own_expiry);
void G_SetTimerDialogRealTime(struct gtimerdialog_s *dialog, float seconds);
void G_ClearTimerDialogRealTime(void);

#endif
