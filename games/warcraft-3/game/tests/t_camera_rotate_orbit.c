#ifdef BZ_TESTS
/*
 * SetCameraRotateMode against a Warcraft III 1.29.2 capture (#414; the probe and its numbers are in
 * docs/games/warcraft-3/cinematics.md#setcamerarotatemode). Retail turns the whole camera round the point: the target
 * orbits it from where it was and the view turns with it, counter-clockwise from above for a positive sweep. The
 * rotation field keeps reading what was last set, the turned view holds after the turn, SetCameraPosition is
 * ignored while it holds and a pan ends it. The camera started at (0, -768), rotation 90, distance 1650, AoA 304.
 * The test scripts run without Blizzard.j's initialized globals, so π and 180/π are written out.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

/* The probe's opening camera: SetCameraPosition and the three fields, realized into the player state. */
static gameClient_t *cro_setup(void) {
    gameClient_t *gc = &game.clients[0];
    level.time = 100;
    gc->ps.number = 0;
    gc->camera.state.viewangles = MAKE(vec3_t, 56.0f, 0.0f, 180.0f);
    gc->camera.old_state = gc->camera.state;
    gc->camera.start_time = gc->camera.end_time = level.time;
    gc->camera.rotate.active = false;
    G_ClearCameraPan(gc);
    currentplayer = &gc->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraPosition(0.0, -768.0)\n"
        "  call SetCameraField(CAMERA_FIELD_ROTATION, 90.0, 0.0)\n"
        "  call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)\n"
        "  call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)\n"
        "endfunction\n"));
    G_RunClients();
    return gc;
}

/* Runs the clients at `ms` after the setup and checks the realized camera with the JASS getters, to 1 unit. */
static void cro_check(uint32_t ms, float tx, float ty, float ex, float ey, float rot) {
    char src[1024];
    level.time = 100 + ms;
    G_RunClients();
    snprintf(src, sizeof(src),
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(RAbsBJ(GetCameraTargetPositionX() - %.3f) < 1.0, \"target x\")\n"
        "  call BJassAssert(RAbsBJ(GetCameraTargetPositionY() - %.3f) < 1.0, \"target y\")\n"
        "  call BJassAssert(RAbsBJ(GetCameraEyePositionX() - %.3f) < 1.0, \"eye x\")\n"
        "  call BJassAssert(RAbsBJ(GetCameraEyePositionY() - %.3f) < 1.0, \"eye y\")\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_ROTATION) * 57.2957795 - %.3f) < 0.1, \"rotation\")\n"
        "endfunction\n", tx, ty, ex, ey, rot);
    T_ASSERT(run_test_jass(src));
}

/* Probe A: a quarter turn round a point 512 east of the target; probe B then turns back the other way from there. */
TEST(wc3_camera_rotate_orbit, the_target_orbits_the_point_and_the_view_turns_with_it) {
    cro_setup();
    cro_check(0, 0.0f, -768.0f, 0.0f, -1690.668f, 90.0f);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraRotateMode(GetCameraTargetPositionX() + 512.0, GetCameraTargetPositionY(), 1.5707963, 4.0)\n"
        "endfunction\n"));
    cro_check(2000, 149.961f, -1130.039f, 802.386f, -1782.463f, 90.0f);
    cro_check(4000, 512.0f, -1280.0f, 1434.667f, -1280.0f, 90.0f);
    cro_check(6000, 512.0f, -1280.0f, 1434.667f, -1280.0f, 90.0f);
    /* B: a negative sweep turns clockwise, and the view starts again from the rotation field, not the turned view. */
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraRotateMode(GetCameraTargetPositionX() + 512.0, GetCameraTargetPositionY(), -1.5707963, 4.0)\n"
        "endfunction\n"));
    cro_check(10000, 1024.0f, -768.0f, 101.332f, -768.0f, 90.0f);
    currentplayer = NULL;
}

/* Probe F: SetCameraPosition does not move the held turn and SetCameraField(ROTATION) does not turn it; a pan ends it
 * and the view faces the rotation field again. */
TEST(wc3_camera_rotate_orbit, setters_leave_the_held_turn_and_a_pan_ends_it) {
    cro_setup();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraPosition(1000.0, 0.0)\n"
        "  call SetCameraRotateMode(1512.0, 0.0, 1.5707963, 1.0)\n"
        "endfunction\n"));
    cro_check(1000, 1512.0f, -512.0f, 2434.667f, -512.0f, 90.0f);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraPosition(-1000.0, 0.0)\n"
        "  call SetCameraField(CAMERA_FIELD_ROTATION, 0.0, 0.0)\n"
        "endfunction\n"));
    cro_check(1250, 1512.0f, -512.0f, 2434.667f, -512.0f, 0.0f);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraField(CAMERA_FIELD_ROTATION, 90.0, 0.0)\n"
        "  call PanCameraToTimed(0.0, 0.0, 0.0)\n"
        "endfunction\n"));
    cro_check(1500, 0.0f, 0.0f, 0.0f, -922.668f, 90.0f);
    currentplayer = NULL;
}

/* Probe K: SetCameraPosition in the middle of a turn stops it where it is, as StopCamera does. */
TEST(wc3_camera_rotate_orbit, set_camera_position_mid_turn_freezes_it) {
    cro_setup();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraPosition(1012.0, -12.0)\n"
        "  call SetCameraRotateMode(500.0, 0.0, 3.1415927, 2.0)\n"
        "endfunction\n"));
    level.time = 100 + 1250;
    G_RunClients();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraPosition(-2000.0, -2000.0)\n"
        "endfunction\n"));
    cro_check(2500, 315.153f, 477.619f, 1167.587f, 830.708f, 90.0f);
    currentplayer = NULL;
}

/* Probe M: a pan right after the call ends the turn before it starts; the target pans and the view does not turn. */
TEST(wc3_camera_rotate_orbit, a_pan_after_the_call_cancels_the_turn) {
    cro_setup();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraRotateMode(512.0, -768.0, 1.5707963, 1.0)\n"
        "  call PanCameraToTimed(-500.0, -768.0, 1.0)\n"
        "endfunction\n"));
    cro_check(1000, -500.0f, -768.0f, -500.0f, -1690.668f, 90.0f);
    currentplayer = NULL;
}

/* Not captured in 1.29.2: the player's own scroll ends the held turn as a pan does, so it is not stuck where the turn
 * left the camera; the view faces the rotation field again. */
TEST(wc3_camera_rotate_orbit, the_players_scroll_ends_the_held_turn) {
    edict_t *const ent = &g_edicts[0];
    gameClient_t *gc = cro_setup();
    gameClient_t *const old = ent->client;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraRotateMode(512.0, -768.0, 1.5707963, 1.0)\n"
        "endfunction\n"));
    cro_check(1000, 512.0f, -1280.0f, 1434.667f, -1280.0f, 90.0f);
    ent->client = gc;
    gc->no_control = false;
    G_ClientSetCameraPosition(ent, &MAKE(vec2_t, -500.0f, -768.0f));
    ent->client = old;
    cro_check(1250, -500.0f, -768.0f, -500.0f, -1690.668f, 90.0f);
    currentplayer = NULL;
}

#endif
