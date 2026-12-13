/* Only the test copies of the frame loops include this header before their first SDL call. */
#ifndef test_ui_clock_h
#define test_ui_clock_h
#include <SDL2/SDL_timer.h>

Uint32 Test_UITicks(void);
void Test_UIDelay(Uint32 ms);

#define SDL_GetTicks Test_UITicks
#define SDL_Delay Test_UIDelay
#endif
