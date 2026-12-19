#ifdef BZ_TESTS
#include "t_utils.h"

/* #3006, tools/parity/probes/main-camera.j: main() runs while the map loads, the players begin after it, and beginning
 * wrote each player's default camera distance over the one main() had set. 1.29.2 starts with the script's. */
#define CMD_DEFAULT 2050.0f // world units; the default distance both players chose, unlike the game's 1650

/* Runs main() for two players as a map load does, then lets both begin with a default distance of their own. */
static void cmd_begin(cstring_t calls) {
    char script[1024];
    setup_test_world();
    currentplayer = NULL; /* the host and a guest: a camera call in main() reaches every player's own camera */
    FOR_LOOP(i, 2) {
        gameClient_t *gc = &game.clients[i];
        g_edicts[i].client = gc;
        gc->ps.number = i;
        gc->connected = true;
        gc->camera.state.target_distance = gc->ps.distance = WC3_CAMERA_DEFAULT_DISTANCE; /* as G_SpawnEntities does */
        gc->camera.old_state = gc->camera.state;
        gc->camera.start_time = gc->camera.end_time = G_Time();
        level.camera_preferences[i] = (clientCameraPreference_t){0};
    }
    snprintf(script, sizeof(script),
        "function main takes nothing returns nothing\n"
        "  local camerasetup setup = CreateCameraSetup()\n"
        "  call CameraSetupSetField(setup, CAMERA_FIELD_TARGET_DISTANCE, 1200, 0)\n"
        "  %s\n"
        "endfunction\n", calls);
    T_ASSERT(run_test_jass(script));
    level.scriptsStarted = true;
    FOR_LOOP(i, 2) {
        inputCmd_t const cmd = { .action = BZ_INPUT_CAMERA_PREFERENCE, .camera_preference = { CMD_DEFAULT, 3100.0f } };
        globals.ClientInput(&g_edicts[i], &cmd);
        globals.ClientBegin(&g_edicts[i]);
    }
}

static void cmd_end(void) {
    FOR_LOOP(i, 2) level.camera_preferences[i] = (clientCameraPreference_t){0};
    level.started = level.scriptsStarted = false;
    reset_entities();
}

static void cmd_expect(cstring_t calls, float distance) {
    cmd_begin(calls);
    FOR_LOOP(i, 2) {
        T_FEQ(game.clients[i].camera.state.target_distance, distance, 0.001f);
        T_FEQ(game.clients[i].ps.distance, distance, 0.001f);
    }
    cmd_end();
}

TEST(wc3_camera_main_distance, a_distance_main_set_survives_the_players_beginning) {
    cmd_expect("call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000, 0)", 1000.0f);
    cmd_expect("call AdjustCameraField(CAMERA_FIELD_TARGET_DISTANCE, -450, 0)", 1200.0f);
}

TEST(wc3_camera_main_distance, a_camera_setup_main_applied_survives_too) {
    cmd_expect("call CameraSetupApply(setup, false, false)", 1200.0f);
    cmd_expect("call CameraSetupApplyForceDuration(setup, false, 0)", 1200.0f);
}

TEST(wc3_camera_main_distance, a_player_begins_at_their_default_unless_main_set_a_distance) {
    cmd_expect("", CMD_DEFAULT);
    cmd_expect("call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340, 0)", CMD_DEFAULT);
    cmd_expect("call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000, 0)\n  call ResetToGameCamera(0)", CMD_DEFAULT);
}

/* 1.29.2 read 1650 and 304 on the line after ResetToGameCamera(0); ours read the 1000 and 320 set before it. */
TEST(wc3_camera_main_distance, a_reset_camera_reads_back_at_once) {
    cmd_begin("call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000, 0)\n"
              "  call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 320, 0)\n"
              "  call ResetToGameCamera(0)\n"
              "  call SetCameraQuickPosition(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE), "
              "GetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK) * 57.29578)");
    T_FEQ(game.clients[0].camera.quick_position.x, WC3_CAMERA_DEFAULT_DISTANCE, 0.01f);
    T_FEQ(game.clients[0].camera.quick_position.y, 304.0f, 0.01f);
    cmd_end();
}

TEST(wc3_camera_main_distance, a_timed_change_from_main_keeps_running) {
    cmd_begin("call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000, 6)");
    T_FEQ(game.clients[1].camera.state.target_distance, 1000.0f, 0.001f);
    T_EQ(game.clients[1].camera.end_time - game.clients[1].camera.start_time, 6000);
    cmd_end();
    cmd_begin("call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340, 6)");
    T_FEQ(game.clients[1].camera.state.target_distance, CMD_DEFAULT, 0.001f);
    T_FEQ(game.clients[1].camera.old_state.target_distance, CMD_DEFAULT, 0.001f);
    T_EQ(game.clients[1].camera.end_time - game.clients[1].camera.start_time, 6000);
    cmd_end();
}
#endif
