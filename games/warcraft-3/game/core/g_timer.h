#ifndef G_TIMER_H
#define G_TIMER_H

#include <stdbool.h>

struct gtimer_s;
float G_TimerElapsed(struct gtimer_s const *timer, bool own_expiry);

#endif
