#ifndef cl_input_local_h
#define cl_input_local_h

#include "client.h"

#include <SDL2/SDL.h>

/* Cmd_TokenizeString's 64-token limit includes the command name. */
#define CL_SELECTION_CANDIDATE_LIMIT (MAX_SELECTED_ENTITIES - 1u)

/* Controller input owns one relative touch contact. The pointer itself always lives in mouse.origin. */
typedef struct {
    vec2_t last;
    int pad, finger;
    bool touching, active;
} padCursor_t;

bool CL_PadCursorStick(padCursor_t *cursor, vec2_t stick, float dt);
#if !defined(__EMSCRIPTEN__) && SDL_VERSION_ATLEAST(2, 0, 14)
bool CL_PadCursorTouch(padCursor_t *cursor, SDL_ControllerTouchpadEvent const *event);
#endif

bool CL_MouseOverGameplayUI(void);
bool CL_GameplayInputReady(void);
bool CL_InputFocused(void);
cstring_t CL_HeldOrderWords(void);
void CL_UpdateCursorGrab(void);
void CL_SetCameraPosition(vec2_t position);

void CL_ResetInput(void);
uint32_t CL_SelectionLimit(void);
void CL_ApplySelection(uint32_t const *ids, uint32_t n);
void CL_ApplySelectionCandidates(uint32_t const *ids, uint32_t n);
void CL_SelectBox(uint32_t const *ids, uint32_t n, bool add);

/* Minimap click-to-move-camera. Returns true if the click was on the minimap
 * (and the camera was recentered). No-op / false without a minimap. */
bool CL_TryMinimapClick(float x, float y);
void CL_UpdateMinimapDrag(float x, float y);
void CL_EndMinimapDrag(void);
bool CL_MinimapKeyEvent(int key, bool repeat);

#endif
