/* test_client_replay_exit.c — a replay that ends without a score screen returns to Single Player as 1.29.2's does
 * (issue #845): measured in 1.29.2 on a map that calls EndGame(false), the replay's last frame held 1000 to 1120 ms at
 * 1x and at 4x, real time whatever the speed, then cut to the Single Player menu without a fade. A replay that ended
 * on its score screen stays there for its OK (test_client_replay_score.c). Uses test_client_replay.c's FS stubs and
 * replay writer; CL_Disconnect is test_client_stubs.c's, which only sets ca_disconnected. */
#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"

cstring_t tcr_write(void);      /* test_client_replay.c */
void crs_score_screen(void);    /* test_client_replay_score.c */
void test_client_stubs_init(void);

/* A replay at 8x, played until its last frame shows. */
static void cre_play_to_the_end(void) {
    CL_ReplayStop();
    cls.state = ca_disconnected;
    T_ASSERT(CL_ReplayStart(tcr_write()));
    cl.refresh_prepped = true;
    CL_ReplayFrame(16);
    cl_replay.speed = CL_REPLAY_NUM_SPEEDS - 1;
    for (uint32_t i = 0; i < 100 && cl_replay.time < CL_ReplayEnd(); i++) CL_ReplayFrame(100);
    T_EQ(cl_replay.time, CL_ReplayEnd());
    T_EQ(cls.state, ca_active);
}

static void cre_done(void) {
    CL_WindowClear();
    CL_ReplayStop();
    cls.state = ca_disconnected;
}

TEST(replay_playback, a_replay_without_a_score_screen_leaves_a_second_after_its_end) {
    cre_play_to_the_end();
    CL_ReplayFrame(CL_REPLAY_EXIT_MSEC - 1); /* the last frame holds, at 8x as at 1x */
    T_EQ(cls.state, ca_active);
    T_ASSERT(cl_replay.paused);
    CL_ReplayFrame(1);
    T_EQ(cls.state, ca_disconnected); /* CL_Disconnect: CL_DisconnectMenu shows Single Player */
    cre_done();
}

TEST(replay_playback, seeking_back_from_the_end_starts_the_hold_again) {
    cre_play_to_the_end();
    CL_ReplayFrame(CL_REPLAY_EXIT_MSEC - 100);
    CL_ReplaySeek(cl_replay.rp.header.start);
    cl_replay.paused = false; /* the viewer presses play again */
    CL_ReplayFrame(100);
    T_EQ(cls.state, ca_active);
    for (uint32_t i = 0; i < 100 && cl_replay.time < CL_ReplayEnd(); i++) CL_ReplayFrame(100);
    CL_ReplayFrame(CL_REPLAY_EXIT_MSEC - 1);
    T_EQ(cls.state, ca_active); /* the hold counted from the new end */
    CL_ReplayFrame(1);
    T_EQ(cls.state, ca_disconnected);
    cre_done();
}

TEST(replay_playback, a_replay_ending_on_its_score_screen_waits_for_ok) {
    test_client_stubs_init();
    CL_WindowClear();
    cre_play_to_the_end();
    crs_score_screen();
    FOR_LOOP(i, 30) CL_ReplayFrame(100);
    T_EQ(cls.state, ca_active);
    cre_done();
}
