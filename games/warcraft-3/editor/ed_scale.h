/*
 * ed_scale.h - the editor's UI scale (ed_scale.c, docs/editor/ui-scale.md). ed_main.c sets ed.scale at Init, divides
 * the window by it each frame and passes each event through Ed_Scaled; ed_gl.c draws editor pixels onto the drawable.
 */
#ifndef ed_scale_h
#define ed_scale_h

#include "ed_local.h"

/* The scale for this run, logged: ed_scale when set, else the desktop's, 1 to ED_MAX_SCALE. */
float Ed_Scale(void);
/* A pointer event with its place in editor pixels. */
SDL_Event Ed_Scaled(SDL_Event const *in);

#endif
