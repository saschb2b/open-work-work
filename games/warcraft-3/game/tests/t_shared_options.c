#ifdef BZ_TESTS
/*
 * t_shared_options.c — what is chosen in Options on one machine of a co-op player is that machine's own (issue #3303,
 * docs/games/warcraft-3/coop-campaign.md#options-of-each-machine). Both play the host's one campaign player, and the
 * game kept every choice by player: the guest's client, which tells its own before begin and on each change, set the
 * host's as well. A text's end, a scene's and an error's reached only the first of the two. The counts over the Gold
 * Mines are in t_mine_workers.c, what the server does in tests/test_server_shared_seat_view.c.
 */
#include "t_utils.h"
#include "t_quick_cast.h"
#include "../player/camera_prefs.h"
#include "../player/selection_prefs.h"

#define SVO_HOST 0  // view; the host's machine, the player's own
#define SVO_GUEST 1 // view; the second machine on the seat

static cstring_t const svo_idle = "function main takes nothing returns nothing\nendfunction\n";

/* One player on two machines, both in the game; the script's main() is over. */
static edict_t *svo_begin(cstring_t script) {
    setup_test_world();
    G_ResetClientViews();
    UI_ResetHud();
    G_ResetCustomKeys();
    g_edicts[0].client->connected = true;
    currentplayer = NULL;
    T_ASSERT(run_test_jass(script));
    level.started = level.scriptsStarted = true;
    return &g_edicts[0];
}

static void svo_end(void) {
    globals.ClientView(&g_edicts[0], SVO_GUEST, CLIENT_VIEW_GONE);
    G_ResetClientViews();
    UI_ResetHud();
    G_ResetCustomKeys();
    level.started = level.scriptsStarted = false;
}

/* A command of one machine, in its view, as the server passes it on (SV_ExecuteUserCommand). */
static void svo_command(uint32_t view, uint32_t argc, cstring_t *argv) {
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_ENTER);
    globals.ClientCommand(&g_edicts[0], argc, argv);
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_EXIT);
}

static void svo_choose(uint32_t view, cstring_t cvar, cstring_t value) {
    svo_command(view, 3, (cstring_t[]){ "userinfo", cvar, value });
}

static void svo_keys(uint32_t view, cstring_t text) {
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_ENTER);
    globals.ClientUserText(&g_edicts[0], text);
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_EXIT);
}

static void svo_prefer(uint32_t view, float distance) {
    inputCmd_t const cmd = { .action = BZ_INPUT_CAMERA_PREFERENCE, .camera_preference = { distance, 2900.0f } };
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_ENTER);
    globals.ClientInput(&g_edicts[0], &cmd);
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_EXIT);
}

/* What the game answers while the machine of `view` acts. */
static int32_t svo_ask(uint32_t view, int32_t (*question)(gameClient_t *client)) {
    int32_t answer;
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_ENTER);
    answer = question(g_edicts[0].client);
    globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_EXIT);
    return answer;
}

static int32_t svo_limit(gameClient_t *client) { return (int32_t)G_SelectionLimit(client); }
static int32_t svo_army(gameClient_t *client) { return G_BoxLeavesWorkers(client); }
static int32_t svo_modern(gameClient_t *client) { return UI_ClientModernHud(client); }
static int32_t svo_keys_on(gameClient_t *client) { return G_CustomKeysOn(client); }
static int32_t svo_distance(gameClient_t *client) { return (int32_t)client->camera.state.target_distance; }
static int32_t svo_reset(gameClient_t *client) { return (int32_t)G_ClientCameraDefaultDistance(client); }
static int32_t svo_x(gameClient_t *client) { return (int32_t)client->camera.state.position.x; }

/* The Peasant's hotkey as the card of the machine shows it. */
static int32_t svo_peasant(gameClient_t *client) {
    gameClient_t *const before = ui_current_client;
    cstring_t key;
    ui_current_client = client;
    key = G_CustomKeyText("hpea", "Hotkey");
    ui_current_client = before;
    return key ? *key : 0;
}

/* What was written of one layer since svo_record: to each machine, how often, how often with a frame the test looks
 * for, and what was addressed to no machine, which reaches both. */
static struct {
    __typeof__(gi.UnicastView) unicast_view;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    bool (*wanted)(uiFrame_t const *frame);
    int32_t layer, writing, addressed; /* the layer looked for, the one being written, the machine addressed now */
    bool opened, found;                /* svc_layout was written, its layer comes next; the frame is in this write */
    struct { uint32_t all, with; } sent[2];
    uint32_t shared;
} svo;

static void svo_unicast_view(edict_t *ent, int32_t view) { svo.addressed = view, svo.unicast_view(ent, view); }

static void svo_write(pfWriteType_t type, void const *value) {
    if (type == PF_UIFRAME && value && svo.wanted && svo.wanted(value)) svo.found = true;
    if (type != PF_BYTE || !value) return;
    int32_t const byte = *(int32_t const *)value;
    if (svo.opened) svo.writing = byte, svo.opened = false;
    else if (svo.writing < 0 && byte == svc_layout) svo.opened = true;
}

static void svo_unicast(edict_t *ent) {
    if (ent == &g_edicts[0] && svo.writing == svo.layer) {
        svo.shared += svo.addressed < 0;
        FOR_LOOP(i, 2) if (svo.addressed < 0 || svo.addressed == (int32_t)i) svo.sent[i].all++, svo.sent[i].with += svo.found;
    }
    svo.writing = -1, svo.opened = svo.found = false;
}

static void svo_record(int32_t layer, bool (*wanted)(uiFrame_t const *frame)) {
    memset(&svo, 0, sizeof(svo));
    svo.unicast_view = gi.UnicastView, svo.write = gi.Write, svo.unicast = gi.unicast;
    svo.layer = layer, svo.wanted = wanted, svo.writing = svo.addressed = -1;
    gi.UnicastView = svo_unicast_view, gi.Write = svo_write, gi.unicast = svo_unicast;
}

static void svo_stop(void) { gi.UnicastView = svo.unicast_view, gi.Write = svo.write, gi.unicast = svo.unicast; }

static bool svo_is_timer(uiFrame_t const *frame) { return frame->stat == UI_STAT_GAME_CLOCK_TEXT; }
static bool svo_is_subtitle(uiFrame_t const *frame) { return frame->text && strstr(frame->text, "Paladin:|r Listen"); }
static bool svo_is_text(uiFrame_t const *frame) { return frame->text && !strcmp(frame->text, "Choose now"); }
static bool svo_is_error(uiFrame_t const *frame) { return frame->text && !strcmp(frame->text, "Not enough gold."); }

/* The frame's pass over the machines, or the whole frame, with one layer of it recorded. */
static void svo_clients(int32_t layer, bool (*wanted)(uiFrame_t const *frame)) {
    svo_record(layer, wanted);
    G_RunClients();
    svo_stop();
}
static void svo_frame(int32_t layer, bool (*wanted)(uiFrame_t const *frame)) {
    svo_record(layer, wanted);
    level.time += FRAMETIME;
    globals.RunFrame();
    svo_stop();
}

/* The guest's choice counts on the guest's machine and the host's on the host's, whoever speaks last. */
TEST(wc3_shared_options, a_guests_choice_leaves_the_hosts_as_it_was) {
    static struct { cstring_t command, cvar, host, guest; int32_t (*question)(gameClient_t *); int32_t answers[2]; } const rows[] = {
        { "userinfo", "cl_selection_limit", "24", "12", svo_limit, { 24, 12 } },
        { "userinfo", "cl_selection_limit", "12", "24", svo_limit, { 12, 24 } },
        { "userinfo", "cl_box_army", "0", "1", svo_army, { 0, 1 } },
        { "userinfo", "cl_box_army", "1", "0", svo_army, { 1, 0 } },
        { "ui_hud", NULL, "0", "1", svo_modern, { 0, 1 } },
        { "ui_hud", NULL, "1", "0", svo_modern, { 1, 0 } },
    };
    svo_begin(svo_idle);
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) FOR_LOOP(first, 2) FOR_LOOP(n, 2) { /* the host speaks first, then last */
        uint32_t const view = first ^ n;
        cstring_t const value = view ? rows[i].guest : rows[i].host;
        if (rows[i].cvar) svo_choose(view, rows[i].cvar, value);
        else svo_command(view, 2, (cstring_t[]){ rows[i].command, value });
        if (n) FOR_LOOP(v, 2) T_EQ(svo_ask(v, rows[i].question), rows[i].answers[v]);
    }
    FOR_LOOP(view, 2) svo_choose(view, "cl_selection_limit", "24"), svo_choose(view, "cl_box_army", "0");
    svo_end();
}

/* A guest without the option, one with a file and one with an empty file, each beside a host with a file of its own. */
TEST(wc3_shared_options, each_machine_has_its_own_custom_keys) {
    svo_begin(svo_idle);
    svo_keys(SVO_HOST, "[hpea]\nHotkey=Z\n");
    T_EQ(svo_ask(SVO_HOST, svo_peasant), 'Z');
    T_EQ(svo_ask(SVO_GUEST, svo_peasant), 0);
    T_EQ(svo_ask(SVO_GUEST, svo_keys_on), 0);
    svo_keys(SVO_GUEST, "[hpea]\nHotkey=Y\n");
    T_EQ(svo_ask(SVO_HOST, svo_peasant), 'Z');
    T_EQ(svo_ask(SVO_GUEST, svo_peasant), 'Y');
    svo_keys(SVO_GUEST, "");
    T_EQ(svo_ask(SVO_HOST, svo_peasant), 'Z');
    T_EQ(svo_ask(SVO_GUEST, svo_peasant), 0);
    T_EQ(svo_ask(SVO_GUEST, svo_keys_on), 1);
    svo_end();
}

/* The guest has Quick Cast on and the host has not: the host's key waits for a click, the guest's casts at once. */
TEST(wc3_shared_options, each_machine_quick_casts_as_it_chose) {
    qcWorld_t w = qc_begin("-", false);
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 200);
    char caster[16], target[16];
    snprintf(caster, sizeof(caster), "%d", w.caster->s.number);
    snprintf(target, sizeof(target), "%d", foe->s.number);
    cstring_t press[] = { "quickcast", target, "200", "0", "button", "AHtb" };
    svo_choose(SVO_GUEST, "cl_quick_cast", "1");
    svo_command(SVO_GUEST, 2, (cstring_t[]){ "select", caster });
    svo_command(SVO_HOST, 6, press);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_ASSERT(qc_targeting(&w));
    svo_command(SVO_GUEST, 6, press);
    T_EQ(G_GetIssuedOrderId(w.caster), G_OrderId("thunderbolt"));
    T_EQ(G_GetIssuedOrderTarget(w.caster), foe);
    T_ASSERT(qc_targeting(&w)); /* the host's key still waits */
    svo_choose(SVO_GUEST, "cl_quick_cast", "0");
    qc_end(&w);
}

/* Each machine starts at its own default distance and gets it back from a reset. A pan of the script's leaves each its
 * zoom; a distance the script sets is the mission's, on both. The guest took the host's, and set the host's default. */
TEST(wc3_shared_options, each_machine_has_its_own_camera_distance) {
    svo_begin("function svo_look takes nothing returns nothing\n"
              "  call SetCameraPosition(320, 0)\n"
              "endfunction\n"
              "function svo_far takes nothing returns nothing\n"
              "  call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2400, 0)\n"
              "endfunction\n"
              "function svo_back takes nothing returns nothing\n"
              "  call ResetToGameCamera(0)\n"
              "endfunction\n"
              "function main takes nothing returns nothing\nendfunction\n");
    static float const own[2] = { 2050.0f, 1300.0f };
    FOR_LOOP(view, 2) {
        svo_prefer(view, own[view]);
        globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_ENTER);
        globals.ClientBegin(&g_edicts[0]);
        globals.ClientView(&g_edicts[0], view, CLIENT_VIEW_EXIT);
    }
    FOR_LOOP(view, 2) {
        T_EQ(svo_ask(view, svo_distance), (int32_t)own[view]);
        T_EQ(svo_ask(view, svo_reset), (int32_t)own[view]);
    }
    jass_callbyname(level.vm, "svo_look", false);
    FOR_LOOP(view, 2) {
        T_EQ(svo_ask(view, svo_x), 320);
        T_EQ(svo_ask(view, svo_distance), (int32_t)own[view]);
    }
    jass_callbyname(level.vm, "svo_far", false);
    FOR_LOOP(view, 2) T_EQ(svo_ask(view, svo_distance), 2400);
    jass_callbyname(level.vm, "svo_back", false);
    FOR_LOOP(view, 2) T_EQ(svo_ask(view, svo_distance), (int32_t)own[view]);
    svo_end();
}

/* The next machine in a guest's place starts from nothing: it says nothing of a file it has not or of the Classic HUD.
 * The host's choices stay. */
TEST(wc3_shared_options, a_machine_that_leaves_takes_its_choices_along) {
    svo_begin(svo_idle);
    FOR_LOOP(view, 2) {
        svo_keys(view, view ? "[hpea]\nHotkey=Y\n" : "[hpea]\nHotkey=Z\n");
        svo_command(view, 2, (cstring_t[]){ "ui_hud", "1" });
        svo_prefer(view, view ? 1300.0f : 2050.0f);
    }
    globals.ClientView(&g_edicts[0], SVO_GUEST, CLIENT_VIEW_GONE);
    T_EQ(svo_ask(SVO_GUEST, svo_keys_on), 0);
    T_EQ(svo_ask(SVO_GUEST, svo_modern), 0);
    T_EQ(svo_ask(SVO_GUEST, svo_reset), (int32_t)WC3_CAMERA_DEFAULT_DISTANCE);
    T_EQ(svo_ask(SVO_HOST, svo_peasant), 'Z');
    T_EQ(svo_ask(SVO_HOST, svo_modern), 1);
    T_EQ(svo_ask(SVO_HOST, svo_reset), 2050);
    svo_end();
}

/* The elapsed time stands under the clock of the machine that wants it. */
TEST(wc3_shared_options, each_machine_shows_the_game_timer_as_it_chose) {
    svo_begin(svo_idle);
    UI_LoadHudConsole();
    svo_choose(SVO_HOST, "cl_game_timer", "0"), svo_choose(SVO_GUEST, "cl_game_timer", "1");
    level.framenum = 100;
    svo_frame(LAYER_CONSOLE, svo_is_timer);
    T_EQ(svo.sent[SVO_HOST].all, 1u);
    T_EQ(svo.sent[SVO_HOST].with, 0u);
    T_EQ(svo.sent[SVO_GUEST].with, 1u);
    T_EQ(g_edicts[0].client->ps.stats[UI_PLAYERSTAT_GAME_CLOCK], 100u * FRAMETIME / 1000);
    svo_choose(SVO_HOST, "cl_game_timer", "1"), svo_choose(SVO_GUEST, "cl_game_timer", "0");
    svo_frame(LAYER_CONSOLE, svo_is_timer);
    T_EQ(svo.sent[SVO_HOST].with, 1u);
    T_EQ(svo.sent[SVO_GUEST].all, 1u);
    T_EQ(svo.sent[SVO_GUEST].with, 0u);
    svo_choose(SVO_HOST, "cl_game_timer", "0");
    svo_end();
}

/* A scene's line stands among the texts of the machine that wants subtitles, a map that forces them shows it on both.
 * The host's was gone as soon as the guest had them off. */
TEST(wc3_shared_options, each_machine_shows_subtitles_as_it_chose) {
    svo_begin("function svo_speak takes nothing returns nothing\n"
              "  call SetCinematicScene('Hpal', PLAYER_COLOR_RED, \"Paladin\", \"Listen\", 6, 4)\n"
              "endfunction\n"
              "function svo_force takes nothing returns nothing\n"
              "  call ForceCinematicSubtitles(true)\n"
              "endfunction\n"
              "function main takes nothing returns nothing\nendfunction\n");
    g_edicts[0].client->ps.client_ui_state = CLIENT_UI_GAME;
    svo_choose(SVO_GUEST, "cl_subtitles", "0");
    jass_callbyname(level.vm, "svo_speak", false);
    svo_clients(LAYER_MESSAGE, svo_is_subtitle);
    T_EQ(svo.sent[SVO_HOST].with, 1u);
    T_EQ(svo.sent[SVO_GUEST].all, 1u);
    T_EQ(svo.sent[SVO_GUEST].with, 0u);
    memset(&g_edicts[0].client->message, 0, sizeof(g_edicts[0].client->message));
    jass_callbyname(level.vm, "svo_force", false);
    jass_callbyname(level.vm, "svo_speak", false);
    svo_clients(LAYER_MESSAGE, svo_is_subtitle);
    FOR_LOOP(view, 2) T_EQ(svo.sent[view].with, 1u);
    svo_end();
}

/* A text that fades and a scene that ends are news to both machines. The pass told the first one and took the news
 * back, so the guest kept a faded text and the portrait of a scene that was over. */
TEST(wc3_shared_options, both_machines_see_a_text_and_a_scene_end) {
    edict_t *ent = svo_begin("function main takes nothing returns nothing\n"
                             "  call SetCinematicScene('Hpal', PLAYER_COLOR_RED, \"Paladin\", \"Listen\", 6, 4)\n"
                             "endfunction\n");
    ent->client->ps.client_ui_state = CLIENT_UI_GAME;
    svo_choose(SVO_GUEST, "cl_subtitles", "1");
    UI_ShowText(ent, NULL, "Choose now", 1);
    svo_clients(LAYER_MESSAGE, svo_is_text);
    FOR_LOOP(view, 2) T_EQ(svo.sent[view].with, 1u);
    level.time += 1500; /* half a second into its fade */
    svo_clients(LAYER_MESSAGE, svo_is_text);
    FOR_LOOP(view, 2) T_EQ(svo.sent[view].all, 1u);
    level.time += 5000; /* past the scene's six seconds */
    svo_clients(LAYER_PORTRAIT, NULL);
    FOR_LOOP(view, 2) T_EQ(svo.sent[view].all, 1u);
    svo_end();
}

/* An error a guest's click gets stands on the guest's screen for its time and goes. The game kept one line for both
 * machines, whose end the host's took, so the guest's error stayed until the next one. */
TEST(wc3_shared_options, an_error_goes_from_the_machine_that_got_it) {
    edict_t *ent = svo_begin(svo_idle);
    G_CommandErrorReset();
    svo_record(WC3_LAYER_COMMAND_ERROR, svo_is_error);
    globals.ClientView(ent, SVO_GUEST, CLIENT_VIEW_ENTER);
    G_ShowCommandNotificationText(ent, "Not enough gold.");
    globals.ClientView(ent, SVO_GUEST, CLIENT_VIEW_EXIT);
    svo_stop();
    T_EQ(svo.sent[SVO_HOST].all, 0u);
    T_EQ(svo.sent[SVO_GUEST].with, 1u);
    svo_clients(WC3_LAYER_COMMAND_ERROR, svo_is_error);
    FOR_LOOP(view, 2) T_EQ(svo.sent[view].all, 0u);
    level.time += 10100;
    svo_clients(WC3_LAYER_COMMAND_ERROR, svo_is_error);
    T_EQ(svo.sent[SVO_HOST].all, 0u);
    T_EQ(svo.sent[SVO_GUEST].all, 1u);
    T_EQ(svo.sent[SVO_GUEST].with, 0u);
    svo_end();
}

/* A line given by a guest's command while the game is paused is written to both with the next paused frame. */
TEST(wc3_shared_options, both_machines_see_a_line_of_a_paused_game) {
    edict_t *ent = svo_begin(svo_idle);
    ent->client->ps.client_ui_state = CLIENT_UI_GAME;
    svo_choose(SVO_GUEST, "cl_subtitles", "1");
    level.pause.by = 1;
    globals.ClientView(ent, SVO_GUEST, CLIENT_VIEW_ENTER);
    UI_ShowText(ent, NULL, "Choose now", 10);
    G_PauseFlushMessages();
    globals.ClientView(ent, SVO_GUEST, CLIENT_VIEW_EXIT);
    svo_record(LAYER_MESSAGE, svo_is_text);
    globals.PausedFrame(FRAMETIME);
    svo_stop();
    FOR_LOOP(view, 2) T_EQ(svo.sent[view].with, 1u);
    level.pause.by = 0;
    svo_end();
}

/* What stands at a place of the Classic or the Modern HUD is written to each machine by itself. */
TEST(wc3_shared_options, each_machine_is_written_its_own_layout) {
    static struct { int32_t layer; void (*write)(edict_t *ent); } const layers[] = {
        { LAYER_UNIT_SHORTCUTS, UI_WriteUnitShortcutLayer },
        { WC3_LAYER_TIMERDIALOG, UI_WriteTimerDialogs },
        { WC3_LAYER_LEADERBOARD, UI_WriteLeaderboard },
        { WC3_LAYER_MULTIBOARD, UI_WriteMultiboard },
    };
    edict_t *ent = svo_begin(svo_idle);
    svo_command(SVO_GUEST, 2, (cstring_t[]){ "ui_hud", "1" });
    FOR_LOOP(i, sizeof(layers) / sizeof(*layers)) {
        svo_record(layers[i].layer, NULL);
        layers[i].write(ent);
        svo_stop();
        T_EQ(svo.shared, 0u);
        FOR_LOOP(view, 2) T_EQ(svo.sent[view].all, 1u);
        svo_record(layers[i].layer, NULL); /* within a command it is the machine's that sent it alone */
        globals.ClientView(ent, SVO_GUEST, CLIENT_VIEW_ENTER);
        layers[i].write(ent);
        globals.ClientView(ent, SVO_GUEST, CLIENT_VIEW_EXIT);
        svo_stop();
        T_EQ(svo.sent[SVO_HOST].all, 0u);
        T_EQ(svo.sent[SVO_GUEST].all, 1u);
    }
    svo_end();
}
#endif
