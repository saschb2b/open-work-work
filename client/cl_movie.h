#ifndef cl_movie_h
#define cl_movie_h

#include "common/common.h"
#include "keys.h"

/* Optional full-screen movie playback (client/cl_movie.c). */
void CL_MovieInit(void);
void CL_Movie_f(void);
bool CL_PlayModelCinematic(cstring_t path);
bool CL_PlayMovie(cstring_t path);
bool CL_MovieActive(void);
void CL_MovieUpdate(void);
void CL_MovieDraw(void);
bool CL_MovieKeyEvent(keyCode_t key, bool down);
void CL_MovieShutdown(void);
void CL_MovieCancel(void);

/* The model scene and the movie a map leaves for the end of its game (client/cl_ending.c). */
void CL_EndingTake(void);
void CL_EndingDrop(void);
bool CL_EndingScene(void);
void CL_EndingFrame(void);
#ifdef BZ_TESTS
void CL_TestEndingBegin(cstring_t model, cstring_t movie);
void CL_TestEndingEnd(void);
#endif

#endif
