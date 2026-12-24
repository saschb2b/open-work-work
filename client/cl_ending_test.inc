/* Tests of cl_ending.c with a renderer that knows one model scene. A movie needs FFmpeg and its file, so here one is
 * only ever passed over. */
#include "shared/test.h"

static struct {
    refExport_t re;
    uint32_t loads;
    PATHSTR loaded;
} cl_ending_test;

static model_t *CL_TestEndingLoad(cstring_t path) {
    cl_ending_test.loads++;
    strlcpy(cl_ending_test.loaded, path, sizeof(cl_ending_test.loaded));
    return strcmp(path, "Scene.mdl") ? NULL : (model_t *)&cl_ending_test;
}

static bool CL_TestEndingInfo(model_t *model, modelInfo_t *info) {
    (void)model;
    *info = (modelInfo_t){ .sequenceCount = 1, .cameraCount = 1 };
    return true;
}

static bool CL_TestEndingLength(model_t const *model, cstring_t anim, uint32_t *duration) {
    (void)model, (void)anim;
    *duration = 1000;
    return true;
}

static void CL_TestEndingRelease(model_t *model) { (void)model; }
static void CL_TestEndingCameras(uintptr_t instance) { (void)instance; }
static void CL_TestEndingFilm(drawCinematicFrame_t const *frame) { (void)frame; } /* with FFmpeg, as in CI */

static void CL_TestEndingNames(cstring_t model, cstring_t movie) {
    strlcpy(cl.configstrings[CS_END_MODEL], model, sizeof(cl.configstrings[CS_END_MODEL]));
    strlcpy(cl.configstrings[CS_END_MOVIE], movie, sizeof(cl.configstrings[CS_END_MOVIE]));
}

/* Also cl_main.c's tests. */
void CL_TestEndingBegin(cstring_t model, cstring_t movie) {
    CL_MovieCancel(), CL_EndingDrop();
    cl_ending_test.re = re, cl_ending_test.loads = 0, cl_ending_test.loaded[0] = '\0';
    re.LoadModel = CL_TestEndingLoad, re.GetModelInfo = CL_TestEndingInfo;
    re.GetModelAnimationDuration = CL_TestEndingLength, re.ReleaseModel = CL_TestEndingRelease;
    re.ReleaseEntityCameraEvents = CL_TestEndingCameras, re.DrawCinematicFrame = CL_TestEndingFilm;
    CL_TestEndingNames(model, movie);
}

void CL_TestEndingEnd(void) {
    CL_MovieCancel(), CL_EndingDrop();
    CL_TestEndingNames("", "");
    re = cl_ending_test.re;
}

/* 1.29.2 shows nothing when the script asks and the scene when the game ends (#2878). */
TEST(client_ending, a_scene_waits_for_the_games_end_and_plays_once) {
    CL_TestEndingBegin("Scene.mdl", "");
    CL_EndingFrame();
    T_ASSERT(!CL_MovieActive());
    T_EQ(cl_ending_test.loads, 0u);

    CL_EndingTake();
    CL_EndingFrame();
    T_ASSERT(CL_MovieActive());
    T_STREQ(cl_ending_test.loaded, "Scene.mdl");
    CL_EndingFrame(); /* it goes on */
    T_EQ(cl_ending_test.loads, 1u);

    CL_MovieCancel(); /* Escape */
    CL_EndingTake(); /* the score screen is still up, then the menu comes */
    CL_EndingFrame();
    T_ASSERT(!CL_MovieActive());
    T_EQ(cl_ending_test.loads, 1u);
    CL_TestEndingEnd();
}

TEST(client_ending, the_model_scene_comes_before_the_movie) {
    CL_TestEndingBegin("Scene.mdl", "Movies\\HumanEd.mpq");
    CL_EndingTake();
    T_ASSERT(CL_EndingScene());
    T_STREQ(cl_ending[1], "Movies\\HumanEd.mpq");
    CL_MovieCancel();
    T_ASSERT(!CL_EndingScene()); /* no such movie here: passed over */
    T_STREQ(cl_ending[1], "");
    CL_TestEndingEnd();
}

TEST(client_ending, a_missing_scene_holds_nothing_up) {
    CL_TestEndingBegin("None.mdl", "Movies\\None.mpq");
    CL_EndingTake();
    T_ASSERT(!CL_EndingScene());
    T_STREQ(cl_ending_test.loaded, "None.mdl");
    T_ASSERT(!CL_MovieActive());
    CL_TestEndingEnd();
}

/* The score screen is the one sign of the end that every player's client gets, a host's and a guest's alike. */
TEST(client_ending, the_score_screen_starts_the_scene) {
    uint8_t buf[64];
    sizeBuf_t msg;
    SZ_Init(&msg, buf, sizeof(buf));
    CL_WindowClear();
    CL_TestEndingBegin("Scene.mdl", "");
    MSG_WriteByte(&msg, svc_window), MSG_WriteByte(&msg, UI_WINDOW_OPEN);
    MSG_WriteLong(&msg, 9), MSG_WriteLong(&msg, 109);
    MSG_WriteLong(&msg, UI_WINDOW_MODAL | UI_WINDOW_PRESENTATION | UI_WINDOW_NO_PAUSE);
    MSG_WriteLong(&msg, 0), MSG_WriteShort(&msg, 0); /* no frames */
    MSG_WriteLong(&msg, 1), MSG_WriteByte(&msg, 0); /* the empty text alone */
    msg.readcount = 0;
    CL_ParseServerMessage(&msg);
    T_ASSERT(CL_WindowPresentationActive());

    CL_EndingFrame();
    T_ASSERT(CL_MovieActive());
    CL_WindowClear();
    CL_TestEndingEnd();
}
