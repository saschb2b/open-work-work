/* test_menu_lan_refresh_clock.c — an open LAN list asks for games every LAN_REFRESH_MSEC (2 s) on the menu's frame
 * clock, and a live host's game stays listed and selected through every refresh (issue #2238). M_Refresh used to hand
 * the screens the absolute time where they expect the frame's milliseconds, so after two seconds the list probed on
 * every frame and the client (CL_LANExpireServers: a host is dropped after CL_LAN_MAX_MISSED probes without a reply)
 * dropped a host whose answer took four frames, then listed it again: the row came and went, and Join acted on the
 * index of a row that was gone. The fake LAN layer here keeps the client's contract: each probe ages the listed host,
 * a host that missed 3 probes is dropped, and the host answers MLR_LATENCY_MSEC after each probe. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MLR_FRAME_MSEC 16 // ms; one menu frame at about 60 fps
#define MLR_LATENCY_MSEC 100 // ms; a loaded host's answer to a probe arrives this much later
#define MLR_MAX_MISSED 3 // probes; client/cl_main.c's CL_LAN_MAX_MISSED

static struct {
    menuLanGame_t games[2];
    uint32_t count, missed, probes, answer_at, joined;
    bool host_up;
} mlr;

static void mlr_probe(void) {
    mlr.probes++;
    if (mlr.count && mlr.missed >= MLR_MAX_MISSED) mlr.count = 0;
    else mlr.missed++;
    if (mlr.host_up && !mlr.answer_at) mlr.answer_at = M_Time() + MLR_LATENCY_MSEC;
}
static uint32_t mlr_count(void) { return mlr.count; }
static bool mlr_server(uint32_t index, menuLanGame_t *out) { return index < mlr.count && (*out = mlr.games[index], true); }
static void mlr_connect(uint32_t index) { mlr.joined = index; }

/* One menu frame: a due answer lists the host again first, as CL_ReadPackets runs before the menu draws. */
static void mlr_frame(void) {
    if (mlr.answer_at && M_Time() >= mlr.answer_at) mlr.answer_at = 0, mlr.missed = 0, mlr.count = 1;
    test_glue_tick(MLR_FRAME_MSEC);
}

static void mlr_open(void) {
    test_glue_setup();
    mi.LAN_RefreshServers = mlr_probe, mi.LAN_NumServers = mlr_count, mi.LAN_Server = mlr_server;
    mi.LAN_ConnectServer = mlr_connect;
    mlr = (typeof(mlr)){ .joined = UINT32_MAX, .host_up = true };
    mlr.games[0] = (menuLanGame_t){ .address = "192.0.2.10:27910", .hostname = "Alpha", .host = "Host",
                                     .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2, .slots = 2, .open = 1 };
    mlr.games[1] = (menuLanGame_t){ .address = "192.0.2.20:27910", .hostname = "Beta", .host = "Other",
                                     .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2, .slots = 2, .open = 1 };
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
}

TEST(menu_lan_refresh_clock, a_live_host_stays_listed_and_selected_across_refreshes) {
    menuImport_t saved = mi;
    uint32_t gone = 0, unselected = 0;
    frameDef_t *creator;

    mlr_open();
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    while (!mlr.count) mlr_frame();
    test_glue_tick(0);
    Cmd_ExecuteString("menu_lan_select 0");
    T_NOT_NULL(creator = UI_FindFrame("GameCreatorValue"));
    if (!creator) { mi = saved; return; }
    uint32_t const start = M_Time(), probes = mlr.probes;
    while (M_Time() - start < 20000) {
        mlr_frame();
        gone += !mlr.count;
        unselected += strcmp(creator->Text, "Host") != 0; /* the selected game's pane names its host */
    }
    T_EQ(gone, 0u);
    T_EQ(unselected, 0u);
    /* every 2 s: about ten probes in twenty seconds, not one per frame */
    T_ASSERT(mlr.probes - probes >= 9u && mlr.probes - probes <= 11u);
    Cmd_ExecuteString("menu_lan_join");
    T_EQ(mlr.joined, 0u);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Join reads the list as the client holds it now: a row that left since the last frame is not joined, and neither is
 * the game that took its index. It used to pass on the stale index, which the client ignored or gave to another host. */
TEST(menu_lan_refresh_clock, join_refuses_a_row_that_left_since_the_last_frame) {
    menuImport_t saved = mi;
    frameDef_t *dialog;

    mlr_open();
    mlr.count = 1, mlr.host_up = false;
    test_glue_tick(MLR_FRAME_MSEC);
    Cmd_ExecuteString("menu_lan_select 0");
    mlr.count = 0; /* Alpha drops before the menu's next frame */
    Cmd_ExecuteString("menu_lan_join");
    T_EQ(mlr.joined, UINT32_MAX);
    T_NOT_NULL(dialog = UI_FindFrame("DialogWar3"));
    if (dialog) T_ASSERT(!dialog->hidden);

    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    mlr.count = 1;
    test_glue_tick(MLR_FRAME_MSEC);
    Cmd_ExecuteString("menu_lan_select 0");
    mlr.games[0] = mlr.games[1]; /* Alpha left and Beta now holds its index */
    Cmd_ExecuteString("menu_lan_join");
    T_EQ(mlr.joined, UINT32_MAX);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
