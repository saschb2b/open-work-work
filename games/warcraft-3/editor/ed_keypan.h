/*
 * ed_keypan.h - panning the viewport with the arrow keys (ed_keypan.c, docs/editor/viewport-keys.md). ed_main.c hands
 * it every event and runs it once a frame.
 */
#ifndef ed_keypan_h
#define ed_keypan_h

#include "ed_local.h"

void Ed_KeyPanEvent(SDL_Event const *event);
void Ed_KeyPanFrame(uint32_t msec);

#endif
