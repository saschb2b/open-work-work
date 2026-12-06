/*
 * ed_gamecam.h - the View menu's Snap to Game Camera (ed_gamecam.c, docs/editor/game-camera.md). ed_we.c loads it with
 * World Editor's strings, ed_ui.c draws its item in the View menu and hands it the keys first.
 */
#ifndef ed_gamecam_h
#define ed_gamecam_h

#include "ed_local.h"

void Ed_LoadGameCam(stbIniCache_t const *ini);
bool Ed_GameCamParse(cstring_t script, w3cCamera_t *out);
void Ed_GameCamSnap(void);
void Ed_GameCamMenu(void);
bool Ed_GameCamKey(SDL_Event const *event);

#endif
