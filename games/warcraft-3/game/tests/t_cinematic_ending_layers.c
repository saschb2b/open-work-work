#ifdef BZ_TESTS
/*
 * t_cinematic_ending_layers.c — ShowInterface(false) / CinematicModeBJ layer visibility and message delivery
 * across single-player and multi-client/LAN matches (issue #2771, retail 1.29.2 measured).
 *
 * Retail 1.29.2 hides gameplay console chrome, multiboards and standing leaderboards under ShowInterface(false), while
 * keeping LAYER_CINEMATIC, LAYER_MESSAGE (DisplayText* / DisplayTimedText*; typed chat waits, t_transmission_text.c)
 * and timer dialogs visible and live. Counter-Strike TD's ending cinematic (CinematicModeBJ +
 * CameraSetupApplyForPlayer + DisplayTimedTextToForce + TriggerSleepAction + CustomVictoryBJ) relies on
 * LAYER_MESSAGE staying visible and updated during CLIENT_UI_CINEMATIC.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);
void setup_test_world(void);

#define CEL_MAX_MSGS 8 // max captured LAYER_MESSAGE text frames per client in one capture window

typedef struct {
    uint32_t layer_writes[MAX_LAYOUT_LAYERS];
    uint32_t layer_frames[MAX_LAYOUT_LAYERS];
    uint32_t msg_count;
    char msg_text[CEL_MAX_MSGS][96];
    uint8_t msg_alpha[CEL_MAX_MSGS];
} celClientCap_t;

static struct {
    __typeof__(gi.Write) old_write;
    __typeof__(gi.unicast) old_unicast;
    bool in_layout, layer_pending;
    uint32_t layer;
    uint32_t cur_frames;
    uint32_t cur_msg_count;
    char cur_msg_text[CEL_MAX_MSGS][96];
    uint8_t cur_msg_alpha[CEL_MAX_MSGS];
    celClientCap_t clients[4];
} cel_cap;

static void cel_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && data) {
        int32_t const byte = *(int32_t const *)data;
        if (!cel_cap.in_layout) {
            if (byte == svc_layout) {
                cel_cap.in_layout = cel_cap.layer_pending = true;
                cel_cap.cur_frames = cel_cap.cur_msg_count = 0;
            }
            return;
        }
        if (cel_cap.layer_pending) {
            cel_cap.layer = (uint32_t)byte;
            cel_cap.layer_pending = false;
        }
        return;
    }
    if (type != PF_UIFRAME || !data || !cel_cap.in_layout || cel_cap.layer_pending) return;
    uiFrame_t const *frame = data;
    cel_cap.cur_frames++;
    if (cel_cap.layer == LAYER_MESSAGE && frame->flags.type == FT_TEXT && cel_cap.cur_msg_count < CEL_MAX_MSGS) {
        snprintf(cel_cap.cur_msg_text[cel_cap.cur_msg_count], sizeof(cel_cap.cur_msg_text[0]), "%s",
                 frame->text ? frame->text : "");
        cel_cap.cur_msg_alpha[cel_cap.cur_msg_count] = frame->color.a;
        cel_cap.cur_msg_count++;
    }
}

static void cel_unicast(edict_t *ent) {
    if (cel_cap.in_layout && !cel_cap.layer_pending && ent && ent->client &&
        ent->client->ps.number < 4 && cel_cap.layer < MAX_LAYOUT_LAYERS) {
        celClientCap_t *c = &cel_cap.clients[ent->client->ps.number];
        c->layer_writes[cel_cap.layer]++;
        c->layer_frames[cel_cap.layer] = cel_cap.cur_frames;
        if (cel_cap.layer == LAYER_MESSAGE) {
            c->msg_count = cel_cap.cur_msg_count;
            FOR_LOOP(i, cel_cap.cur_msg_count) {
                strlcpy(c->msg_text[i], cel_cap.cur_msg_text[i], sizeof(c->msg_text[0]));
                c->msg_alpha[i] = cel_cap.cur_msg_alpha[i];
            }
        }
    }
    cel_cap.in_layout = cel_cap.layer_pending = false;
    cel_cap.cur_frames = cel_cap.cur_msg_count = 0;
}

static void cel_begin_capture(void) {
    memset(&cel_cap, 0, sizeof(cel_cap));
    cel_cap.old_write = gi.Write;
    cel_cap.old_unicast = gi.unicast;
    gi.Write = cel_write;
    gi.unicast = cel_unicast;
}

static void cel_clear_capture(void) {
    memset(cel_cap.clients, 0, sizeof(cel_cap.clients));
    cel_cap.in_layout = cel_cap.layer_pending = false;
    cel_cap.cur_frames = cel_cap.cur_msg_count = 0;
}

static void cel_end_capture(void) {
    gi.Write = cel_cap.old_write;
    gi.unicast = cel_cap.old_unicast;
}

static void cel_run_frames_until(uint32_t ms) {
    level.started = level.scriptsStarted = true;
    while (level.time < ms) {
        level.time += 100;
        globals.RunFrame();
    }
}

static bool cel_has_msg(uint32_t player, cstring_t needle) {
    if (player >= 4) return false;
    FOR_LOOP(i, cel_cap.clients[player].msg_count)
        if (strstr(cel_cap.clients[player].msg_text[i], needle)) return true;
    return false;
}

static mapPlayer_t const cel_human = { .used = true, .playerType = kPlayerTypeHuman };
static mapPlayer_t const cel_computer = { .used = true, .playerType = kPlayerTypeComputer };

static void cel_seat_lan_players(bool on) {
    game.clients[0].mapplayer = on ? &cel_human : NULL;
    game.clients[1].mapplayer = on ? &cel_human : NULL;
    game.clients[2].mapplayer = on ? &cel_computer : NULL;
    game.clients[3].mapplayer = NULL;
    if (on) {
        game.clients[0].connected = true;
        game.clients[1].connected = true;
        game.clients[2].connected = false;
        game.clients[3].connected = false;
        snprintf(game.clients[0].jass.name, sizeof(game.clients[0].jass.name), "HostRed");
        snprintf(game.clients[1].jass.name, sizeof(game.clients[1].jass.name), "GuestBlue");
        game.clients[0].ps.name = game.clients[0].jass.name;
        game.clients[1].ps.name = game.clients[1].jass.name;
    }
}

static void cel_clear_messages(void) {
    FOR_LOOP(i, 4) {
        memset(&game.clients[i].message, 0, sizeof(game.clients[i].message));
        memset(&game.clients[i].message_log, 0, sizeof(game.clients[i].message_log));
    }
}

/* Counter-Strike TD's ending flow across two connected LAN players (Player 0 host + Player 1 guest):
 * Player(2) food reaching 0 triggers ConditionalTriggerExecute(VictoryCinematic), which enters cinematic mode,
 * applies the ending camera per player, displays the victory credits message, sleeps, and prints multiplayer
 * victory lines. Both host and guest must receive CLIENT_UI_CINEMATIC, camera snap, and live LAYER_MESSAGE text. */
TEST(wc3_cinematic_ending_layers, ending_cinematic_reaches_host_and_guest_with_messages_and_camera) {
    static cstring_t const script =
        "globals\n"
        "  force everyone = null\n"
        "  camerasetup endCam = null\n"
        "  trigger nextRound = null\n"
        "  trigger victoryCine = null\n"
        "  unit boss = null\n"
        "endglobals\n"
        "function apply_cam takes nothing returns nothing\n"
        "  if GetLocalPlayer() == GetEnumPlayer() then\n"
        "    call CameraSetupApplyForceDuration(endCam, true, 0.0)\n"
        "  endif\n"
        "endfunction\n"
        "function victory_actions takes nothing returns nothing\n"
        "  if IsPlayerInForce(GetLocalPlayer(), everyone) then\n"
        "    call ClearTextMessages()\n"
        "    call ShowInterface(false, 0.0)\n"
        "    call EnableUserControl(false)\n"
        "  endif\n"
        "  call ForForce(everyone, function apply_cam)\n"
        "  if IsPlayerInForce(GetLocalPlayer(), everyone) then\n"
        "    call DisplayTimedTextToPlayer(GetLocalPlayer(), 0.0, 0.0, 10.0, \"Congratulations you saved the village!\")\n"
        "  endif\n"
        "  call TriggerSleepAction(2.0)\n"
        "  call DisplayTimedTextFromPlayer(Player(0), 0.0, 0.0, 60.0, \"%s is victorious!\")\n"
        "endfunction\n"
        "function next_round_actions takes nothing returns nothing\n"
        "  if TriggerEvaluate(victoryCine) then\n"
        "    call TriggerExecute(victoryCine)\n"
        "  endif\n"
        "endfunction\n"
        "function kill_boss takes nothing returns nothing\n"
        "  call KillUnit(boss)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set everyone = CreateForce()\n"
        "  call ForceEnumPlayers(everyone, null)\n"
        "  set endCam = CreateCameraSetup()\n"
        "  call CameraSetupSetField(endCam, CAMERA_FIELD_TARGET_DISTANCE, 2421.0, 0.0)\n"
        "  call CameraSetupSetDestPosition(endCam, -17.0, 4.0, 0.0)\n"
        "  set victoryCine = CreateTrigger()\n"
        "  call TriggerAddAction(victoryCine, function victory_actions)\n"
        "  set nextRound = CreateTrigger()\n"
        "  call TriggerRegisterPlayerStateEvent(nextRound, Player(2), PLAYER_STATE_RESOURCE_FOOD_USED, LESS_THAN_OR_EQUAL, 0.0)\n"
        "  call TriggerAddAction(nextRound, function next_round_actions)\n"
        "  call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 20.0, \"Stale pre-cine message\")\n"
        "  call DisplayTimedTextToPlayer(Player(1), 0.0, 0.0, 20.0, \"Stale pre-cine message\")\n"
        "  set boss = CreateUnit(Player(2), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call TimerStart(CreateTimer(), 0.5, false, function kill_boss)\n"
        "endfunction\n";

    setup_test_world();
    cel_clear_messages();
    cel_seat_lan_players(true);
    UI_LoadHudMessage();
    cel_begin_capture();

    T_ASSERT(run_test_jass(script));
    T_ASSERT(!jass_rterror_pending(level.vm));

    cel_run_frames_until(1000);
    T_ASSERT(!jass_rterror_pending(level.vm));

    FOR_LOOP(p, 2) {
        gameClient_t const *gc = &game.clients[p];
        T_EQ(gc->ps.client_ui_state, CLIENT_UI_CINEMATIC);
        T_ASSERT(gc->no_control);
        /* Gameplay HUD chrome and the boards hidden; cinematic, messages and timers visible. */
        T_ASSERT((gc->ps.uiflags & (1u << LAYER_CONSOLE)) != 0u);
        T_ASSERT((gc->ps.uiflags & (1u << LAYER_COMMANDBAR)) != 0u);
        T_ASSERT((gc->ps.uiflags & (1u << WC3_LAYER_MULTIBOARD)) != 0u);
        T_EQ(gc->ps.uiflags & (1u << LAYER_CINEMATIC), 0u);
        T_EQ(gc->ps.uiflags & (1u << LAYER_MESSAGE), 0u);
        T_EQ(gc->ps.uiflags & (1u << WC3_LAYER_TIMERDIALOG), 0u);
        T_ASSERT((gc->ps.uiflags & (1u << WC3_LAYER_LEADERBOARD)) != 0u);
        T_EQ(gc->ps.uiflags & (1u << LAYER_CLIENT_MESSAGE), 0u);
        T_FEQ(gc->camera.state.position.x, -17.0f, 0.5f);
        T_FEQ(gc->camera.state.position.y, 4.0f, 0.5f);
        T_FEQ(gc->camera.state.target_distance, 2421.0f, 0.5f);
        T_ASSERT(cel_cap.clients[p].layer_writes[LAYER_CINEMATIC] > 0u);
        T_ASSERT(cel_cap.clients[p].layer_writes[LAYER_MESSAGE] > 0u);
        T_ASSERT(cel_has_msg(p, "Congratulations you saved the village!"));
        T_ASSERT(!cel_has_msg(p, "Stale pre-cine message"));
    }
    /* Negative control: unseated slot 3 stays in normal gameplay state and gets no writes. */
    T_EQ(game.clients[3].ps.client_ui_state, CLIENT_UI_GAME);
    T_EQ(cel_cap.clients[3].layer_writes[LAYER_MESSAGE], 0u);

    /* After TriggerSleepAction(2.0), DisplayTimedTextFromPlayer also reaches both host and guest. */
    cel_clear_capture();
    cel_run_frames_until(3200);
    FOR_LOOP(p, 2) {
        T_ASSERT(cel_cap.clients[p].layer_writes[LAYER_MESSAGE] > 0u);
        T_ASSERT(cel_has_msg(p, "HostRed is victorious!"));
        T_ASSERT(cel_has_msg(p, "Congratulations you saved the village!"));
    }

    cel_end_capture();
    cel_seat_lan_players(false);
    cel_clear_messages();
}

/* SetCinematicScene and DisplayTimedText* coexist in CLIENT_UI_CINEMATIC without duplicating the transmission text
 * into LAYER_MESSAGE, and paused frames (CustomVictoryDialogBJ's PauseGame(true)) continue fading LAYER_MESSAGE. */
TEST(wc3_cinematic_ending_layers, cinematic_scene_coexists_with_messages_and_paused_fades) {
    gameClient_t *gc = &game.clients[0];

    setup_test_world();
    cel_clear_messages();
    gc->connected = true;
    UI_LoadHudMessage();
    cel_begin_capture();

    level.time = 100;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    call ShowInterface(false, 0.0)\n"
        "    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 4.0, \"Victory credits\")\n"
        "    call SetCinematicScene('hfoo', PLAYER_COLOR_RED, \"Captain\", \"Dialogue line\", 8.0, 2.0)\n"
        "  endif\n"
        "endfunction\n"));
    G_RunClients();
    T_EQ(gc->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    T_EQ(gc->ps.uiflags & (1u << LAYER_MESSAGE), 0u);
    T_ASSERT(cel_cap.clients[0].layer_writes[LAYER_CINEMATIC] > 0u);
    T_ASSERT(cel_cap.clients[0].layer_writes[LAYER_MESSAGE] > 0u);
    T_EQ(cel_cap.clients[0].msg_count, 1u);
    T_STREQ(cel_cap.clients[0].msg_text[0], "Victory credits");
    T_EQ(cel_cap.clients[0].msg_alpha[0], 255);

    /* While script-paused in cinematic mode, real-time fade rewrites LAYER_MESSAGE with updated alpha. */
    G_SetScriptPaused(true);
    cel_clear_capture();
    globals.PausedFrame(5500);
    T_ASSERT(cel_cap.clients[0].layer_writes[LAYER_MESSAGE] > 0u);
    T_EQ(cel_cap.clients[0].msg_count, 1u);
    T_EQ(cel_cap.clients[0].msg_alpha[0], 127);

    cel_clear_capture();
    globals.PausedFrame(2000);
    T_ASSERT(cel_cap.clients[0].layer_writes[LAYER_MESSAGE] > 0u);
    T_EQ(cel_cap.clients[0].msg_alpha[0], 0);
    G_SetScriptPaused(false);

    /* ClearTextMessages during cinematic mode empties LAYER_MESSAGE (including faded spacers) on the next write. */
    cel_clear_capture();
    UI_ShowText(&g_edicts[0], NULL, "Temp line", 10.0f);
    G_RunClients();
    T_EQ(cel_cap.clients[0].msg_count, 2u);
    T_STREQ(cel_cap.clients[0].msg_text[0], "Temp line");
    T_EQ(cel_cap.clients[0].msg_alpha[0], 255);
    T_EQ(cel_cap.clients[0].msg_alpha[1], 0);
    cel_clear_capture();
    UI_ClearTextMessages(&g_edicts[0]);
    G_RunClients();
    T_ASSERT(cel_cap.clients[0].layer_writes[LAYER_MESSAGE] > 0u);
    T_EQ(cel_cap.clients[0].msg_count, 0u);

    cel_end_capture();
    cel_clear_messages();
}

/* Retail 1.29.2 hides multiboards and a leaderboard that stands under ShowInterface(false) while keeping timer dialogs
 * visible, and restores both boards cleanly on ShowInterface(true). A leaderboard displayed in cinematic mode shows
 * there (tools/parity/probes/input-cinematic-boards.j). */
TEST(wc3_cinematic_ending_layers, show_interface_hides_the_boards_until_a_leaderboard_is_displayed_again) {
    gameClient_t *gc = &game.clients[0];

    setup_test_world();
    cel_clear_messages();
    gc->connected = true;
    UI_LoadHudCorner();
    UI_LoadHudTimerDialogs();
    UI_LoadHudLeaderboards();
    UI_LoadHudMultiboard();
    cel_begin_capture();

    T_ASSERT(run_test_jass(
        "globals\n"
        "  multiboard mb = null\n"
        "  leaderboard lb = null\n"
        "  timer tmr = null\n"
        "  timerdialog td = null\n"
        "endglobals\n"
        "function show_boards takes nothing returns nothing\n"
        "  local multiboarditem it = null\n"
        "  set mb = CreateMultiboard()\n"
        "  call MultiboardSetTitleText(mb, \"Wave Board\")\n"
        "  call MultiboardSetRowCount(mb, 1)\n"
        "  call MultiboardSetColumnCount(mb, 1)\n"
        "  set it = MultiboardGetItem(mb, 0, 0)\n"
        "  call MultiboardSetItemValue(it, \"90\")\n"
        "  call MultiboardReleaseItem(it)\n"
        "  call MultiboardDisplay(mb, true)\n"
        "  set lb = CreateLeaderboard()\n"
        "  call LeaderboardSetLabel(lb, \"Lives Left\")\n"
        "  call PlayerSetLeaderboard(Player(0), lb)\n"
        "  call LeaderboardAddItem(lb, \"Red\", 30, Player(0))\n"
        "  call LeaderboardDisplay(lb, true)\n"
        "endfunction\n"
        "function show_timer takes nothing returns nothing\n"
        "  set tmr = CreateTimer()\n"
        "  call TimerStart(tmr, 45.0, false, null)\n"
        "  set td = CreateTimerDialog(tmr)\n"
        "  call TimerDialogSetTitle(td, \"Next Wave\")\n"
        "  call TimerDialogDisplay(td, true)\n"
        "endfunction\n"
        "function hide_ui takes nothing returns nothing\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    call ShowInterface(false, 0.0)\n"
        "  endif\n"
        "endfunction\n"
        "function display_again takes nothing returns nothing\n"
        "  call LeaderboardDisplay(lb, true)\n"
        "endfunction\n"
        "function restore_ui takes nothing returns nothing\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    call ShowInterface(true, 0.0)\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.2, false, function show_boards)\n"
        "  call TimerStart(CreateTimer(), 0.5, false, function show_timer)\n"
        "  call TimerStart(CreateTimer(), 1.0, false, function hide_ui)\n"
        "  call TimerStart(CreateTimer(), 1.3, false, function display_again)\n"
        "  call TimerStart(CreateTimer(), 1.6, false, function hide_ui)\n"
        "  call TimerStart(CreateTimer(), 1.9, false, function restore_ui)\n"
        "endfunction\n"));

    /* At 0.8 s, gameplay mode shows all three: multiboard, leaderboard and timer dialog. */
    cel_run_frames_until(800);
    T_EQ(gc->ps.client_ui_state, CLIENT_UI_GAME);
    T_ASSERT(UI_MultiboardBottom(gc) > 0.0f);
    T_ASSERT(cel_cap.clients[0].layer_frames[WC3_LAYER_LEADERBOARD] > 0u);
    T_ASSERT(cel_cap.clients[0].layer_frames[WC3_LAYER_TIMERDIALOG] > 0u ||
             cel_cap.clients[0].layer_frames[WC3_LAYER_MULTIBOARD] > 0u);

    /* At 1.2 s, ShowInterface(false) hides both boards while keeping the timer dialog visible. */
    cel_clear_capture();
    cel_run_frames_until(1200);
    T_EQ(gc->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    T_EQ(gc->ps.uiflags & (1u << WC3_LAYER_TIMERDIALOG), 0u);
    T_ASSERT((gc->ps.uiflags & (1u << WC3_LAYER_LEADERBOARD)) != 0u);
    T_ASSERT((gc->ps.uiflags & (1u << WC3_LAYER_MULTIBOARD)) != 0u);
    T_FEQ(UI_MultiboardBottom(gc), 0.0f, 0.001f);
    T_ASSERT(cel_cap.clients[0].layer_writes[WC3_LAYER_MULTIBOARD] > 0u);
    T_EQ(cel_cap.clients[0].layer_frames[WC3_LAYER_MULTIBOARD], 0u);
    T_ASSERT(cel_cap.clients[0].layer_writes[WC3_LAYER_TIMERDIALOG] > 0u);
    T_ASSERT(cel_cap.clients[0].layer_frames[WC3_LAYER_TIMERDIALOG] > 0u);

    /* At 1.5 s the script has displayed the leaderboard again. */
    cel_clear_capture();
    cel_run_frames_until(1500);
    T_EQ(gc->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    T_EQ(gc->ps.uiflags & (1u << WC3_LAYER_LEADERBOARD), 0u);
    T_ASSERT((gc->ps.uiflags & (1u << WC3_LAYER_MULTIBOARD)) != 0u);
    T_ASSERT(cel_cap.clients[0].layer_frames[WC3_LAYER_LEADERBOARD] > 0u);

    /* At 1.8 s, a second ShowInterface(false) has hidden it again. */
    cel_run_frames_until(1800);
    T_ASSERT((gc->ps.uiflags & (1u << WC3_LAYER_LEADERBOARD)) != 0u);

    /* At 2.1 s, ShowInterface(true) restores the multiboard cleanly. */
    cel_clear_capture();
    cel_run_frames_until(2100);
    T_EQ(gc->ps.client_ui_state, CLIENT_UI_GAME);
    T_EQ(gc->ps.uiflags, 1u << LAYER_CINEMATIC);
    T_ASSERT(UI_MultiboardBottom(gc) > 0.0f);
    T_ASSERT(cel_cap.clients[0].layer_writes[WC3_LAYER_MULTIBOARD] > 0u ||
             cel_cap.clients[0].layer_writes[WC3_LAYER_TIMERDIALOG] > 0u);

    cel_end_capture();
    UI_ResetHud();
    cel_clear_messages();
}

#endif /* BZ_TESTS */
