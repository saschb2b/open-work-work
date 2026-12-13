#include "test_ui_clock.h"

/* Preserve the frame budget and elapsed times without making a stand-in renderer wait for a display. */
static Uint32 ticks;
Uint32 Test_UITicks(void) { return ticks; }
void Test_UIDelay(Uint32 ms) { ticks += ms; }
