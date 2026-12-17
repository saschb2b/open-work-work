#include "test_ui_clock.h"

/* Preserve the frame budget and elapsed times without making a stand-in renderer wait for a display. */
static Uint64 perf_us;
Uint32 Test_UITicks(void) { return (Uint32)(perf_us / 1000ULL); }
void Test_UIDelay(Uint32 ms) { perf_us += (Uint64)ms * 1000ULL; }
Uint64 Test_UIPerfCounter(void) { return perf_us; }
Uint64 Test_UIPerfFrequency(void) { return 1000000ULL; }
