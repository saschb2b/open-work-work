#ifdef BZ_TESTS
/*
 * #1305: the camera field values 1.29.2 caps when a camera takes them (tools/parity/probes/camera-field-caps.j). Each
 * row sets a field with SetCameraField and reads GetCameraField, then sets it in a camerasetup, reads
 * CameraSetupGetField and reads GetCameraField again after CameraSetupApply. Target distance and far Z take 100..10000,
 * the field of view 20..120 degrees and the Z offset -4096..4096; a camerasetup keeps what it was given, except that a
 * negative distance or Z offset becomes 0. We applied every value as given.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

typedef struct { cstring_t field; float value, get, setup, applied, tol; } cfcRow_t;

/* 1.29.2's answers; angles read back in radians. */
static cfcRow_t const cfc_rows[] = {
    { "CAMERA_FIELD_TARGET_DISTANCE", 12000, 10000, 12000, 10000, 0.5f },
    { "CAMERA_FIELD_TARGET_DISTANCE", 9999, 9999, 9999, 9999, 0.5f },
    { "CAMERA_FIELD_TARGET_DISTANCE", 50, 100, 50, 100, 0.5f },
    { "CAMERA_FIELD_TARGET_DISTANCE", -100, 100, 0, 100, 0.5f },
    { "CAMERA_FIELD_FARZ", 100000, 10000, 100000, 10000, 0.5f },
    { "CAMERA_FIELD_FARZ", 10, 100, 10, 100, 0.5f },
    { "CAMERA_FIELD_FIELD_OF_VIEW", 170, 2.094f, 170, 2.094f, 0.01f },
    { "CAMERA_FIELD_FIELD_OF_VIEW", 5, 0.349f, 5, 0.349f, 0.01f },
    { "CAMERA_FIELD_FIELD_OF_VIEW", 70, 1.222f, 70, 1.222f, 0.01f },
    { "CAMERA_FIELD_ZOFFSET", 100000, 4096, 100000, 4096, 0.5f },
    { "CAMERA_FIELD_ZOFFSET", -100000, -4096, 0, 0, 0.5f },
};

/* Runs one JASS statement block in main; the values it checks come back through BJassAssert. */
static void cfc_run(cstring_t body) {
    char src[1024];
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n%s\nendfunction\n", body);
    T_ASSERT(run_test_jass(src));
    G_RunClients();
}

TEST(wc3_camera_field_caps, a_camera_takes_fields_within_retail_limits) {
    gameClient_t *gc = &game.clients[0];
    gameCamera_t cam;
    char body[768];
    T_ASSERT(CL_GameDefaultCamera(&cam));
    level.time = 100;
    gc->ps.number = 0;
    gc->camera.state.viewangles = MAKE(vec3_t, cam.pitch, 0.0f, cam.yaw);
    gc->camera.state.target_distance = cam.distance;
    gc->camera.state.fov = cam.fov;
    gc->camera.old_state = gc->camera.state;
    gc->camera.start_time = gc->camera.end_time = level.time;
    gc->camera.rotate.active = false;
    G_ClearCameraPan(gc);
    currentplayer = &gc->ps;
    G_RunClients();
    FOR_LOOP(i, sizeof(cfc_rows) / sizeof(cfc_rows[0])) {
        cfcRow_t const *r = &cfc_rows[i];
        snprintf(body, sizeof(body), "  call SetCameraField(%s, %g, 0)", r->field, r->value);
        cfc_run(body);
        snprintf(body, sizeof(body),
                 "  local camerasetup s = CreateCameraSetup()\n"
                 "  call BJassAssert(RAbsBJ(GetCameraField(%s) - %g) <= %g, \"get %s %g\")\n"
                 "  call CameraSetupSetField(s, %s, %g, 0)\n"
                 "  call BJassAssert(RAbsBJ(CameraSetupGetField(s, %s) - %g) <= %g, \"setup %s %g\")\n"
                 "  call CameraSetupApply(s, false, false)",
                 r->field, r->get, r->tol, r->field, r->value, r->field, r->value, r->field, r->setup, r->tol,
                 r->field, r->value);
        cfc_run(body);
        snprintf(body, sizeof(body), "  call BJassAssert(RAbsBJ(GetCameraField(%s) - %g) <= %g, \"applied %s %g\")",
                 r->field, r->applied, r->tol, r->field, r->value);
        cfc_run(body);
    }
    currentplayer = NULL;
}
#endif
