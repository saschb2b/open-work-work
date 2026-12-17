/* Only the test copies of the frame loops include this header before their first SDL call. */
#ifndef test_ui_clock_h
#define test_ui_clock_h
#include <SDL2/SDL_timer.h>

Uint32 Test_UITicks(void);
void Test_UIDelay(Uint32 ms);
Uint64 Test_UIPerfCounter(void);
Uint64 Test_UIPerfFrequency(void);

#define SDL_GetTicks Test_UITicks
#define SDL_Delay Test_UIDelay
#define SDL_GetPerformanceCounter Test_UIPerfCounter
#define SDL_GetPerformanceFrequency Test_UIPerfFrequency
#endif
