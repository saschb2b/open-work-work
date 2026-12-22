/* Only the commands suite's copy of client/cl_update.c includes this header, before its first SDL call: a test can let
 * a worker thread finish before its starter goes on, as a busy machine does now and then. */
#ifndef test_thread_first_h
#define test_thread_first_h
#include <stdbool.h>
#include <SDL2/SDL_thread.h>

extern bool test_thread_first; /* the worker runs to its end inside SDL_CreateThread */
SDL_Thread *Test_CreateThread(SDL_ThreadFunction fn, const char *name, void *data);

#undef SDL_CreateThread /* a macro of SDL's on Windows */
#define SDL_CreateThread Test_CreateThread
#endif
