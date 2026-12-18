#ifdef BZ_TESTS
/*
 * t_chat_commands.c — map chat command pipeline and camera zoom parity with Warcraft III 1.29.2 (#2760).
 *
 * Covers TriggerRegisterPlayerChatEvent matching (exact, substring, empty/null patterns with exactMatchOnly
 * true or false, case-insensitivity), synchronous per-registration dispatch, per-event GetEventPlayerChatString*
 * retention across multiple triggers and TriggerSleepAction, null return outside chat events, non-slot-0
 * multiplayer senders, immediate zero-duration vs timed GetCameraField readback, and preserving trailing
 * "subgroup"/"formation" words in chat commands.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/chat_lines.h"
#include "../../jass/jass.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void cc_reset_player_camera(gameClient_t *gc) {
    gameCamera_t cam;
    CL_GameDefaultCamera(&cam);
    gc->camera.state.viewangles = MAKE(vec3_t, cam.pitch, 0.0f, cam.yaw);
    gc->camera.state.target_distance = cam.distance;
    gc->camera.state.fov = cam.fov;
    gc->camera.state.z_offset = 0.0f;
    gc->camera.state.near_z = cam.znear;
    gc->camera.state.far_z = cam.zfar;
    gc->camera.old_state = gc->camera.state;
    gc->camera.start_time = gc->camera.end_time = level.time;
    gc->camera.rotate.active = false;
    G_ClearCameraPan(gc);
    gc->ps.distance = cam.distance;
    gc->ps.viewangles = gc->camera.state.viewangles;
    player_set_lens(&gc->ps, &cam);
}

/* Retail 1.29.2: "" and null match every chat line even when exactMatchOnly is true (World Editor's default). */
TEST(wc3_chat_commands, empty_and_null_patterns_match_with_exact_match_only) {
    setup_test_world();
    gameClient_t *human = &game.clients[0];
    human->ps.number = 0;
    human->connected = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer hits = 0\n"
        "endglobals\n"
        "function on_hit takes nothing returns nothing\n"
        "  call BJassAssert(GetEventPlayerChatString() == \"-tip off\", \"chat str\")\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == \"\", \"matched empty\")\n"
        "  set hits = hits + 1\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, hits)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t1 = CreateTrigger()\n"
        "  local trigger t2 = CreateTrigger()\n"
        "  local trigger t3 = CreateTrigger()\n"
        "  local trigger t4 = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(t1, Player(0), \"\", true)\n"
        "  call TriggerAddAction(t1, function on_hit)\n"
        "  call TriggerRegisterPlayerChatEvent(t2, Player(0), \"\", false)\n"
        "  call TriggerAddAction(t2, function on_hit)\n"
        "  call TriggerRegisterPlayerChatEvent(t3, Player(0), null, true)\n"
        "  call TriggerAddAction(t3, function on_hit)\n"
        "  call TriggerRegisterPlayerChatEvent(t4, Player(0), null, false)\n"
        "  call TriggerAddAction(t4, function on_hit)\n"
        "endfunction\n"));
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    T_NOT_NULL(ent);
    G_PlayerChat(ent, "-tip off", false);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 4u);
}

/* Reproduces Tower Wars -tip off and -zoom <value> when catch-all chat triggers also match the same line. */
TEST(wc3_chat_commands, tip_off_and_zoom_keep_matched_string_beside_catchall_triggers) {
    setup_test_world();
    level.time = 1000;
    gameClient_t *human = &game.clients[0];
    human->ps.number = 0;
    human->connected = true;
    cc_reset_player_camera(human);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  boolean tips_enabled = true\n"
        "endglobals\n"
        "function SetCameraFieldForPlayer takes player p, camerafield f, real v, real d returns nothing\n"
        "  if GetLocalPlayer() == p then\n"
        "    call SetCameraField(f, v, d)\n"
        "  endif\n"
        "endfunction\n"
        "function on_tip takes nothing returns nothing\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == \"-tip off\", \"tip match\")\n"
        "  set tips_enabled = false\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1)\n"
        "  call DisplayTextToPlayer(GetTriggerPlayer(), 0.0, 0.0, \"Tips disabled.\")\n"
        "endfunction\n"
        "function on_zoom takes nothing returns nothing\n"
        "  local string s = GetEventPlayerChatString()\n"
        "  local string m = GetEventPlayerChatStringMatched()\n"
        "  local real d = S2R(SubString(s, StringLength(m), StringLength(s)))\n"
        "  call BJassAssert(m == \"-zoom \", \"zoom match\")\n"
        "  if d >= 500.0 then\n"
        "    call SetCameraFieldForPlayer(GetTriggerPlayer(), CAMERA_FIELD_TARGET_DISTANCE, d, 0.0)\n"
        "    if GetLocalPlayer() == GetTriggerPlayer() then\n"
        "      call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE) - d) < 1.0, \"cam imm\")\n"
        "    endif\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, R2I(d))\n"
        "  endif\n"
        "endfunction\n"
        "function on_any takes nothing returns nothing\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == \"\", \"any match\")\n"
        "endfunction\n"
        "function on_dash takes nothing returns nothing\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == \"-\", \"dash match\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t_tip = CreateTrigger()\n"
        "  local trigger t_zoom = CreateTrigger()\n"
        "  local trigger t_any = CreateTrigger()\n"
        "  local trigger t_dash = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(t_tip, Player(0), \"-tip off\", true)\n"
        "  call TriggerAddAction(t_tip, function on_tip)\n"
        "  call TriggerRegisterPlayerChatEvent(t_zoom, Player(0), \"-zoom \", false)\n"
        "  call TriggerAddAction(t_zoom, function on_zoom)\n"
        "  call TriggerRegisterPlayerChatEvent(t_any, Player(0), \"\", true)\n"
        "  call TriggerAddAction(t_any, function on_any)\n"
        "  call TriggerRegisterPlayerChatEvent(t_dash, Player(0), \"-\", false)\n"
        "  call TriggerAddAction(t_dash, function on_dash)\n"
        "endfunction\n"));
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    T_NOT_NULL(ent);
    G_PlayerChat(ent, "-tip off", false);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1u);

    G_PlayerChat(ent, "-zoom 2500", false);
    jass_runevents(level.vm);
    G_RunClients();
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 2500u);
    T_FEQ(human->camera.state.target_distance, 2500.0f, 0.1f);
    T_FEQ(human->ps.distance, 2500.0f, 0.1f);

    /* Case-insensitive match and distance above interactive wc3_camera_max_distance (3000). */
    G_PlayerChat(ent, "-ZOOM 3500", true);
    jass_runevents(level.vm);
    G_RunClients();
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 3500u);
    T_FEQ(human->camera.state.target_distance, 3500.0f, 0.1f);
    T_FEQ(human->ps.distance, 3500.0f, 0.1f);

    /* Negative controls: leading/double/trailing spaces must not match exact "-tip off". */
    human->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    G_PlayerChat(ent, " -tip off", false);
    G_PlayerChat(ent, "-tip  off", false);
    G_PlayerChat(ent, "-tip off ", false);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0u);
}

/* Retail 1.29.2: two matching events on one trigger fire in order with distinct matched strings, and disabling a
 * later trigger inside an earlier trigger's action suppresses it immediately. */
TEST(wc3_chat_commands, duplicate_events_and_immediate_disable_match_retail) {
    setup_test_world();
    gameClient_t *human = &game.clients[0];
    human->ps.number = 0;
    human->connected = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer dup_mask = 0\n"
        "  integer dis_mask = 0\n"
        "  trigger trg_b = null\n"
        "endglobals\n"
        "function on_dup takes nothing returns nothing\n"
        "  local string m = GetEventPlayerChatStringMatched()\n"
        "  if m == \"-dup\" then\n"
        "    set dup_mask = dup_mask * 10 + 1\n"
        "  elseif m == \"-\" then\n"
        "    set dup_mask = dup_mask * 10 + 2\n"
        "  endif\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, dup_mask)\n"
        "endfunction\n"
        "function on_dis_a takes nothing returns nothing\n"
        "  set dis_mask = dis_mask + 1\n"
        "  call DisableTrigger(trg_b)\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, dis_mask)\n"
        "endfunction\n"
        "function on_dis_b takes nothing returns nothing\n"
        "  set dis_mask = dis_mask + 10\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, dis_mask)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger td = CreateTrigger()\n"
        "  local trigger ta = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(td, Player(0), \"-dup\", false)\n"
        "  call TriggerRegisterPlayerChatEvent(td, Player(0), \"-\", false)\n"
        "  call TriggerAddAction(td, function on_dup)\n"
        "  call TriggerRegisterPlayerChatEvent(ta, Player(0), \"-dis\", true)\n"
        "  call TriggerAddAction(ta, function on_dis_a)\n"
        "  set trg_b = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(trg_b, Player(0), \"-dis\", true)\n"
        "  call TriggerAddAction(trg_b, function on_dis_b)\n"
        "endfunction\n"));
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    G_PlayerChat(ent, "-dup", false);
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 12u);
    G_PlayerChat(ent, "-dis", false);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 122u);
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 1u);
}

/* Retail 1.29.2: chat event strings survive TriggerSleepAction across intervening chat, and read null outside chat. */
TEST(wc3_chat_commands, chat_strings_survive_sleep_and_are_null_outside_chat) {
    setup_test_world();
    level.time = 1000;
    gameClient_t *human = &game.clients[0];
    human->ps.number = 0;
    human->connected = true;
    T_ASSERT(run_test_jass(
        "function on_timer takes nothing returns nothing\n"
        "  call BJassAssert(GetEventPlayerChatString() == null, \"outside str null\")\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == null, \"outside match null\")\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 7)\n"
        "endfunction\n"
        "function on_sleep takes nothing returns nothing\n"
        "  call BJassAssert(GetEventPlayerChatString() == \"-sleep\", \"before str\")\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == \"-sleep\", \"before match\")\n"
        "  call TriggerSleepAction(0.2)\n"
        "  call BJassAssert(GetEventPlayerChatString() == \"-sleep\", \"after str\")\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == \"-sleep\", \"after match\")\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 9)\n"
        "endfunction\n"
        "function on_after takes nothing returns nothing\n"
        "  call BJassAssert(GetEventPlayerChatString() == \"-after\", \"intervening str\")\n"
        "  call BJassAssert(GetEventPlayerChatStringMatched() == \"-after\", \"intervening match\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger ts = CreateTrigger()\n"
        "  local trigger ta = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(ts, Player(0), \"-sleep\", true)\n"
        "  call TriggerAddAction(ts, function on_sleep)\n"
        "  call TriggerRegisterPlayerChatEvent(ta, Player(0), \"-after\", true)\n"
        "  call TriggerAddAction(ta, function on_after)\n"
        "  call TimerStart(CreateTimer(), 0.05, false, function on_timer)\n"
        "endfunction\n"));
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    G_PlayerChat(ent, "-sleep", false);
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0u);
    /* Frame 1 (+100 ms): timer runs outside chat, and an intervening chat line fires while on_sleep is still asleep. */
    level.time += FRAMETIME;
    G_RunTimers();
    jass_runevents(level.vm);
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 7u);
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0u);
    G_PlayerChat(ent, "-after", false);
    /* Advance past the 0.2 s TriggerSleepAction deadline. */
    FOR_LOOP(tick, 4) {
        level.time += FRAMETIME;
        G_RunTimers();
        jass_runevents(level.vm);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 9u);
}

/* Permuted multiplayer slots (non-slot-0 human) and multiple chat targets update only the triggering player's camera. */
TEST(wc3_chat_commands, non_slot_zero_multiplayer_zoom_and_chat_targets) {
    setup_test_world();
    level.time = 1000;
    /* Permute client slots so Player(1) lives at game.clients[0] and Player(0) at game.clients[1]. */
    game.clients[0].ps.number = 1;
    game.clients[0].connected = true;
    game.clients[1].ps.number = 0;
    game.clients[1].connected = true;
    game.clients[2].ps.number = 2;
    game.clients[2].connected = true;
    FOR_LOOP(i, 3) cc_reset_player_camera(&game.clients[i]);
    T_ASSERT(run_test_jass(
        "function on_zoom takes nothing returns nothing\n"
        "  local real d = S2R(SubString(GetEventPlayerChatString(), 6, StringLength(GetEventPlayerChatString())))\n"
        "  if GetLocalPlayer() == GetTriggerPlayer() then\n"
        "    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, d, 0.0)\n"
        "  endif\n"
        "  call SetPlayerState(GetTriggerPlayer(), PLAYER_STATE_RESOURCE_GOLD, R2I(d))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= 3\n"
        "    call TriggerRegisterPlayerChatEvent(t, Player(i), \"-zoom \", false)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call TriggerAddAction(t, function on_zoom)\n"
        "endfunction\n"));
    edict_t *p1 = G_GetPlayerEntityByNumber(1);
    edict_t *p2 = G_GetPlayerEntityByNumber(2);
    T_NOT_NULL(p1);
    T_NOT_NULL(p2);
    /* Both players chat in the same frame, with Allies and All targets. */
    G_PlayerChat(p1, "-zoom 2750", false);
    G_PlayerChat(p2, "-zoom 3200", true);
    jass_runevents(level.vm);
    G_RunClients();
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(G_GetPlayerClientByNumber(0)->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0u);
    T_EQ(G_GetPlayerClientByNumber(1)->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2750u);
    T_EQ(G_GetPlayerClientByNumber(2)->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 3200u);
    T_FEQ(G_GetPlayerClientByNumber(0)->ps.distance, 1650.0f, 0.1f);
    T_FEQ(G_GetPlayerClientByNumber(1)->ps.distance, 2750.0f, 0.1f);
    T_FEQ(G_GetPlayerClientByNumber(2)->ps.distance, 3200.0f, 0.1f);
}

/* Retail 1.29.2: timed SetCameraField keeps the starting value on immediate GetCameraField, while duration 0 updates
 * immediately without waiting for the next client tick. */
TEST(wc3_chat_commands, camera_field_immediate_readback_matches_retail) {
    setup_test_world();
    level.time = 1000;
    gameClient_t *human = &game.clients[0];
    human->ps.number = 0;
    human->connected = true;
    cc_reset_player_camera(human);
    currentplayer = &human->ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE) - 1650.0) < 1.0, \"start\")\n"
        "  call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2500.0, 2.0)\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE) - 1650.0) < 1.0, \"timed imm\")\n"
        "  call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2800.0, 0.0)\n"
        "  call BJassAssert(RAbsBJ(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE) - 2800.0) < 1.0, \"zero imm\")\n"
        "endfunction\n"));
    currentplayer = NULL;
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* G_ClientCommand must never strip trailing "subgroup" or "formation" modifier words from chat lines. */
TEST(wc3_chat_commands, say_preserves_subgroup_and_formation_words) {
    setup_test_world();
    gameClient_t *human = &game.clients[0];
    human->ps.number = 0;
    human->connected = true;
    T_ASSERT(run_test_jass(
        "function on_sub takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, StringLength(GetEventPlayerChatString()))\n"
        "endfunction\n"
        "function on_form takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, StringLength(GetEventPlayerChatString()))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger ts = CreateTrigger()\n"
        "  local trigger tf = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(ts, Player(0), \"test subgroup\", true)\n"
        "  call TriggerAddAction(ts, function on_sub)\n"
        "  call TriggerRegisterPlayerChatEvent(tf, Player(0), \"test formation\", true)\n"
        "  call TriggerAddAction(tf, function on_form)\n"
        "endfunction\n"));
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    G_ClientCommand(ent, 3, (cstring_t[]){ "say", "test", "subgroup" });
    G_ClientCommand(ent, 3, (cstring_t[]){ "say_all", "test", "formation" });
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 13u);
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 14u);
}
#endif
