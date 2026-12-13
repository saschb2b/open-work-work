/* test_server_paused_frame.c — a paused game still gets a frame of presentation: every FRAMETIME of real time the
 * server hands the game the milliseconds it stood still (game_export PausedFrame), so text can time out on real time
 * as 1.29.2's does (#809). A running game or an external clock never gets one. */
#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void snt_setup(uint32_t num_edicts);
void snt_teardown(void);

static uint32_t spf_calls, spf_msec, spf_frames;

static void spf_paused_frame(uint32_t msec) { spf_calls++, spf_msec += msec; }
static void spf_run_frame(void) { spf_frames++; }
static bool spf_owns_clock(void) { return true; }
static void spf_sink(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc, (void)length, (void)data, (void)to;
}

static void spf_setup(void) {
    snt_setup(1);
    NET_SetPacketHook(spf_sink);
    ge->PausedFrame = spf_paused_frame, ge->RunFrame = spf_run_frame;
    spf_calls = spf_msec = spf_frames = 0;
}

TEST(server_paused_frame, paused_game_gets_the_real_time_it_stood_still) {
    spf_setup();
    sv.paused = true;
    FOR_LOOP(i, 4) SV_Frame(250);
    T_EQ(spf_calls, 4u);
    T_EQ(spf_msec, 1000u);
    T_EQ(spf_frames, 0u);
    T_EQ(sv.time, 0u);
    snt_teardown();
}

TEST(server_paused_frame, running_game_and_external_clock_get_none) {
    spf_setup();
    sv.next_frame_msec = FRAMETIME;
    FOR_LOOP(i, 4) SV_Frame(250);
    T_ASSERT(spf_frames > 0);
    T_EQ(spf_calls, 0u);
    ge->ExternalOwnsClock = spf_owns_clock;
    FOR_LOOP(i, 4) SV_Frame(250);
    T_EQ(spf_calls, 0u);
    snt_teardown();
}
