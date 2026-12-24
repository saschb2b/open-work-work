/* What a map leaves to be seen when its game is over: one model scene and one movie.
 *
 * The game publishes their names as CS_END_MODEL and CS_END_MOVIE when a script asks for them, so every machine of a
 * network game has them. Each shows them as its own game ends, the model scene first: over its score screen, before the
 * next map, or over the menu when it has left. They used to go through a queue of the host alone, so a guest never saw
 * one, and a model scene cut into the running game (#2878). */
#include "client.h"

static PATHSTR cl_ending[2]; // the names of the game that has ended here: the model scene, then the movie

void CL_EndingDrop(void) { memset(cl_ending, 0, sizeof(cl_ending)); }

/* This client's game is over. A name is taken once: what was seen over the score screen does not come again with the
 * menu. */
void CL_EndingTake(void) {
    FOR_LOOP(i, sizeof(cl_ending) / sizeof(cl_ending[0])) {
        string_t name = cl.configstrings[CS_END_MODEL + i];
        if (!*name) continue;
        strlcpy(cl_ending[i], name, sizeof(cl_ending[i]));
        *name = '\0';
    }
}

/* Starts the next scene, false with none left. One that cannot be played is passed over, not waited for. */
bool CL_EndingScene(void) {
    FOR_LOOP(i, sizeof(cl_ending) / sizeof(cl_ending[0])) {
        PATHSTR path;
        strlcpy(path, cl_ending[i], sizeof(path));
        cl_ending[i][0] = '\0';
        if (*path && (i ? CL_PlayMovie(path) : CL_PlayModelCinematic(path))) return true;
    }
    return false;
}

/* After a frame's packets, so the score screen is not drawn once ahead of the scene that hides it. */
void CL_EndingFrame(void) {
    if (CL_MovieActive()) return;
    if (CL_WindowPresentationActive()) CL_EndingTake();
    CL_EndingScene();
}

#ifdef BZ_TESTS
#include "cl_ending_test.inc"
#endif
