#ifdef BZ_TESTS
/* Natives that present to one machine (camera, interface, user control, pings, transmissions) called in the shared
 * JASS context: retail runs the call on every machine, so every player's client gets it and a query answers each
 * machine its own value (docs/games/warcraft-3/jass-local-player.md). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/cinematic_layers.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);
void setup_test_world(void);

/* KGS TD's intro: a 0.00 s timer trigger turns cinematic mode on for every player, places and pans the camera, and a
 * 4 s periodic timer pans on, rotates, shakes and finally ends the intro. CinematicMode is CinematicModeExBJ's local
 * block from Blizzard.j: ForceEnumPlayers puts every player in the game in the force (not the neutrals or empty
 * slots), so IsPlayerInForce(GetLocalPlayer(), f) is true in each seated player's lane and the branch runs in each of
 * their contexts. */
static cstring_t const intro_script =
    "globals\n"
    "    force everyone = null\n"
    "    timer introTimer = null\n"
    "    integer step = 0\n"
    "endglobals\n"
    "function CinematicMode takes boolean on returns nothing\n"
    "    if IsPlayerInForce(GetLocalPlayer(), everyone) then\n"
    "        call ClearTextMessages()\n"
    "        call ShowInterface(not on, 0.0)\n"
    "        call EnableUserControl(not on)\n"
    "    endif\n"
    "endfunction\n"
    "function IntroStep takes nothing returns nothing\n"
    "    set step = step + 1\n"
    "    if step == 1 then\n"
    "        call PanCameraToTimed(-321.0, 654.0, 4.0)\n"
    "        call SetCameraField(CAMERA_FIELD_ROTATION, 77.0, 0.5)\n"
    "        call CameraSetSourceNoise(20.0, 50.0)\n"
    "    else\n"
    "        call PauseTimer(introTimer)\n"
    "        call CinematicMode(false)\n"
    "        call CameraSetSourceNoise(0.0, 0.0)\n"
    "        call PanCameraToTimed(135.0, 1790.0, 0.0)\n"
    "    endif\n"
    "endfunction\n"
    "function GameStart takes nothing returns nothing\n"
    "    call CinematicMode(true)\n"
    "    call SetCameraPosition(-1234.0, 987.0)\n"
    "    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2345.0, 0.0)\n"
    "    call PanCameraToTimed(432.0, -765.0, 4.0)\n"
    "    call TimerStart(introTimer, 4.0, true, function IntroStep)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "    local trigger t = CreateTrigger()\n"
    "    set everyone = CreateForce()\n"
    "    call ForceEnumPlayers(everyone, null)\n"
    "    set introTimer = CreateTimer()\n"
    "    call TriggerRegisterTimerEvent(t, 0.00, false)\n"
    "    call TriggerAddAction(t, function GameStart)\n"
    "endfunction\n";

static mapPlayer_t const human_slot = { .used = true, .playerType = kPlayerTypeHuman };

/* The intro's players sit in Human slots. ForceEnumPlayers skips empty slots and the neutrals (PR #85, 1.29.2), so
 * with no slot taken the intro's force was empty and nobody got cinematic mode; these tests predate that and broke on
 * dev when both merged. Pass NULL to empty the slots again. */
static void seat_players(mapPlayer_t const *slot) { FOR_LOOP(k, PLAYER_NEUTRAL_AGGRESSIVE) game.clients[k].mapplayer = slot; }

/* Advance the real scheduler (G_RunFrame: timers, trigger events, clients) in 100 ms ticks until ms. */
static void run_frames_until(uint32_t ms) {
    level.started = level.scriptsStarted = true;
    while (level.time < ms) {
        level.time += 100;
        globals.RunFrame();
    }
}

/* The messages one player's machine shows, oldest first, joined with '|' for one comparison. */
static cstring_t presentation_messages(uint32_t number) {
    static char text[512];
    messageLog_t const *log = &game.clients[number].message_log;
    text[0] = '\0';
    FOR_LOOP(i, log->count) {
        if (i) strncat(text, "|", sizeof(text) - strlen(text) - 1);
        strncat(text, log->entries[(log->first + i) % WC3_MESSAGE_LOG_MAX_ENTRIES], sizeof(text) - strlen(text) - 1);
    }
    return text;
}

TEST(wc3_shared_presentation, camera_and_interface_from_timers_reach_every_player) {
    setup_test_world();
    seat_players(&human_slot);
    T_ASSERT(run_test_jass(intro_script));
    run_frames_until(100);
    T_ASSERT(!jass_rterror_pending(level.vm));
    FOR_LOOP(k, PLAYER_NEUTRAL_AGGRESSIVE) {
        gameClient_t const *gc = &game.clients[k];
        if (!G_PlayerInMap(k)) continue; /* the classic test map's players 12-23 have no machine */
        T_EQ(gc->ps.client_ui_state, CLIENT_UI_CINEMATIC);
        T_EQ(gc->ps.uiflags, WC3_CINEMATIC_HIDDEN_UIFLAGS);
        T_ASSERT(gc->no_control);
        T_ASSERT(gc->camera.pan.active);
        T_FEQ(gc->camera.pan.start.x, -1234.0f, 0.001f); T_FEQ(gc->camera.pan.start.y, 987.0f, 0.001f);
        T_FEQ(gc->camera.pan.destination.x, 432.0f, 0.001f); T_FEQ(gc->camera.pan.destination.y, -765.0f, 0.001f);
        T_FEQ(gc->camera.pan.rate.x, (432.0f + 1234.0f) / 4.0f, 0.01f);
        T_FEQ(gc->camera.pan.rate.y, (987.0f + 765.0f) / 4.0f, 0.01f);
        T_FEQ(gc->camera.state.target_distance, 2345.0f, 0.001f);
    }
    /* Nothing presents to a player the map does not have: no lane runs for engine players 12-23 of a classic map. */
    T_ASSERT(!G_PlayerInMap(12) && !game.clients[12].camera.pan.active && !game.clients[23].camera.pan.active);

    /* The periodic timer's first step pans on, starts a half-second rotation and shakes the camera source. */
    run_frames_until(4100);
    FOR_LOOP(k, PLAYER_NEUTRAL_AGGRESSIVE) {
        gameClient_t const *gc = &game.clients[k];
        if (!G_PlayerInMap(k)) continue; /* the classic test map's players 12-23 have no machine */
        T_ASSERT(gc->camera.pan.active);
        T_FEQ(gc->camera.pan.destination.x, -321.0f, 0.001f); T_FEQ(gc->camera.pan.destination.y, 654.0f, 0.001f);
        T_EQ(gc->camera.end_time - gc->camera.start_time, 500u);
        T_FEQ(gc->camera.noise[CAMERA_NOISE_SOURCE].magnitude, 20.0f, 0.001f);
        T_FEQ(gc->camera.noise[CAMERA_NOISE_SOURCE].velocity, 50.0f, 0.001f);
        T_EQ(gc->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    }

    /* The second step ends the intro: the inverse gives every player its interface, control and a still camera. */
    run_frames_until(8100);
    T_ASSERT(!jass_rterror_pending(level.vm));
    FOR_LOOP(k, PLAYER_NEUTRAL_AGGRESSIVE) {
        gameClient_t const *gc = &game.clients[k];
        if (!G_PlayerInMap(k)) continue; /* the classic test map's players 12-23 have no machine */
        T_EQ(gc->ps.client_ui_state, CLIENT_UI_GAME);
        T_EQ(gc->ps.uiflags, 1u << LAYER_CINEMATIC);
        T_ASSERT(!gc->no_control);
        T_ASSERT(!gc->camera.pan.active);
        T_FEQ(gc->camera.state.position.x, 135.0f, 0.001f); T_FEQ(gc->camera.state.position.y, 1790.0f, 0.001f);
        T_FEQ(gc->camera.noise[CAMERA_NOISE_SOURCE].magnitude, 0.0f, 0.001f);
    }
    T_NULL(currentplayer);
    seat_players(NULL);
}

/* A call inside `if GetLocalPlayer() == Player(1)` runs on player 1's machine alone and reaches player 1 only. */
TEST(wc3_shared_presentation, local_player_branch_presents_to_that_player_alone) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(1) then\n"
        "        call ShowInterface(false, 0.0)\n"
        "        call EnableUserControl(false)\n"
        "        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2345.0, 0.0)\n"
        "        call PanCameraToTimed(-321.0, 654.0, 2.0)\n"
        "    endif\n"
        "endfunction\n"));
    FOR_LOOP(k, MAX_PLAYERS) {
        gameClient_t const *gc = &game.clients[k];
        bool const one = k == 1;
        T_EQ(gc->ps.client_ui_state, one ? CLIENT_UI_CINEMATIC : CLIENT_UI_GAME);
        T_EQ(gc->no_control, one);
        T_EQ(gc->camera.pan.active, one);
        T_FEQ(gc->camera.state.target_distance, one ? 2345.0f : 0.0f, 0.001f);
    }
    T_FEQ(game.clients[1].camera.pan.destination.x, -321.0f, 0.001f);
    T_NULL(currentplayer);
}

/* Retail answers a camera or display query on each machine from that machine's own state, so `if GetCameraField(...)
 * > x` takes each player's own branch. The shared context answers per player. */
TEST(wc3_shared_presentation, queries_answer_each_player_its_own_value) {
    setup_test_world();
    FOR_LOOP(k, MAX_PLAYERS) {
        game.clients[k].ps.distance = 1000.0f + 100.0f * k;
        game.clients[k].ps.vieworigin.x = 10.0f * k;
    }
    T_ASSERT(run_test_jass(
        "globals\n"
        "    leaderboard lb = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    local real x = GetCameraTargetPositionX()\n"
        "    if GetCameraField(CAMERA_FIELD_TARGET_DISTANCE) > 1250.0 then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"far \" + I2S(R2I(x)))\n"
        "    else\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"near \" + I2S(R2I(x)))\n"
        "    endif\n"
        "    set lb = CreateLeaderboard()\n"
        "    if GetLocalPlayer() == Player(2) then\n"
        "        call LeaderboardDisplay(lb, true)\n"
        "    endif\n"
        "    if IsLeaderboardDisplayed(lb) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"board\")\n"
        "    endif\n"
        "endfunction\n"));
    T_STREQ(presentation_messages(0), "near 0");
    T_STREQ(presentation_messages(2), "near 20|board");
    T_STREQ(presentation_messages(3), "far 30");
    T_STREQ(presentation_messages(PLAYER_NEUTRAL_PASSIVE), "far 270");
    T_STREQ(presentation_messages(15), "");
    T_NULL(currentplayer);
}

/* KGS TD's 0.00 s timer fires on the first server frame, before a launching client has begun. The client that begins
 * afterwards gets the intro's current state, not the default interface and camera. */
TEST(wc3_shared_presentation, client_beginning_after_the_intro_started_keeps_it) {
    gameClient_t *gc = &game.clients[0];
    setup_test_world();
    seat_players(&human_slot);
    T_ASSERT(run_test_jass(intro_script));
    T_ASSERT(!gc->connected);
    run_frames_until(100);
    globals.ClientBegin(&g_edicts[0]);
    T_ASSERT(gc->connected);
    T_EQ(gc->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    T_ASSERT(gc->no_control);
    T_ASSERT(gc->camera.pan.active);
    T_FEQ(gc->camera.pan.destination.x, 432.0f, 0.001f); T_FEQ(gc->camera.pan.destination.y, -765.0f, 0.001f);
    T_FEQ(gc->camera.state.target_distance, 2345.0f, 0.001f);
    seat_players(NULL);
}

#endif
