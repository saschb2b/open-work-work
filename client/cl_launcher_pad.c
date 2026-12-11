/*
 * cl_launcher_pad.c - Steam Deck Game Mode power-saving and left-stick directional repeat for the launcher
 * (docs/first-run-setup.md, docs/flatpak-steam-deck.md).
 */

#include "client.h"
#include "client/cl_launcher.h"

#define LN_STICK_DEADZONE 16384 // axis units (~50% deflection); prevents stick drift from moving launcher focus
#define LN_STICK_REPEAT_MS 180  // milliseconds; repeat cadence while holding the left stick in one direction

bool CL_LauncherShouldSkipDraw(bool hidden, bool idle, bool game_mode, bool child_running) {
    return hidden || (idle && game_mode && child_running);
}

void CL_LauncherStickReset(clLauncherStick_t *stick) {
    stick->x = stick->y = 0;
    stick->dir = -1;
    stick->next_ms = 0;
}

static int CL_LauncherStickButton(int16_t x, int16_t y) {
    int const ax = x < 0 ? -(int)x : (int)x, ay = y < 0 ? -(int)y : (int)y;
    if (MAX(ax, ay) < LN_STICK_DEADZONE) return -1;
    return ax > ay ? (x > 0 ? SDL_CONTROLLER_BUTTON_DPAD_RIGHT : SDL_CONTROLLER_BUTTON_DPAD_LEFT)
                   : (y > 0 ? SDL_CONTROLLER_BUTTON_DPAD_DOWN : SDL_CONTROLLER_BUTTON_DPAD_UP);
}

/* Translate left-stick tilt into D-pad presses so Steam Deck players can navigate every launcher screen with either. */
void CL_LauncherStickStep(clLauncherStick_t *stick, uint32_t now) {
    int const dir = CL_LauncherStickButton(stick->x, stick->y);
    if (dir < 0) {
        stick->dir = -1;
        stick->next_ms = 0;
        return;
    }
    if (dir != stick->dir || (int32_t)(now - stick->next_ms) >= 0) {
        stick->dir = dir;
        stick->next_ms = now + LN_STICK_REPEAT_MS;
        SDL_Event ev = { .cbutton = { .type = SDL_CONTROLLERBUTTONDOWN, .timestamp = now, .button = (uint8_t)dir,
                                      .state = SDL_PRESSED } };
        CL_LauncherEvent(&ev);
    }
}

bool CL_LauncherStickAxis(clLauncherStick_t *stick, SDL_ControllerAxisEvent const *axis) {
    if (axis->axis == SDL_CONTROLLER_AXIS_LEFTX) stick->x = axis->value;
    else if (axis->axis == SDL_CONTROLLER_AXIS_LEFTY) stick->y = axis->value;
    else return false;
    CL_LauncherStickStep(stick, axis->timestamp ? axis->timestamp : SDL_GetTicks());
    return true;
}
