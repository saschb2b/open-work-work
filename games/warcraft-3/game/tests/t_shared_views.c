#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool run_test_jass(cstring_t src);

/* Co-op campaign, issue #1318: two machines play the host's campaign player on one game client (a shared seat,
 * docs/games/warcraft-3/coop-campaign.md). Each keeps its own camera and selection: a click on the guest's machine
 * selected for both, and a pan on either moved both views. The server names the machine it acts for
 * (game_export.ClientView, server/sv_send.c SV_ClientView); the game keeps each view (g_views.c). */

static edict_t *tsv_unit(float x, float y) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER;
    return unit;
}

/* The command the machine of `view` sends, in that view, as the server's SV_ExecuteUserCommand sends it. */
static void tsv_command(edict_t *clent, uint32_t view, uint32_t argc, cstring_t *argv) {
    globals.ClientView(clent, view, CLIENT_VIEW_ENTER);
    G_ClientCommand(clent, argc, argv);
    globals.ClientView(clent, view, CLIENT_VIEW_EXIT);
}

static void tsv_select(edict_t *clent, uint32_t view, edict_t *unit) {
    char number[16];
    snprintf(number, sizeof(number), "%u", (unsigned)unit->s.number);
    tsv_command(clent, view, 2, (cstring_t[]){ "select", number });
}

static void tsv_pan(edict_t *clent, uint32_t view, float x, float y) {
    globals.ClientView(clent, view, CLIENT_VIEW_ENTER);
    globals.ClientInput(clent, &(inputCmd_t){ .action = BZ_INPUT_FOCUS, .focus = { x, y } });
    globals.ClientView(clent, view, CLIENT_VIEW_EXIT);
}

static edict_t *tsv_world(void) {
    edict_t *clent = &g_edicts[0];
    setup_test_world();
    G_ResetClientViews();
    clent->client->connected = true;
    clent->client->ps.number = 0;
    return clent;
}

TEST(wc3_shared_views, each_machine_selects_on_its_own) {
    edict_t *clent = tsv_world();
    gameClient_t *client = clent->client;
    edict_t *host_pick = tsv_unit(64, 64), *guest_pick = tsv_unit(640, 64);
    entityState_t state;

    tsv_select(clent, 1, guest_pick);
    tsv_select(clent, 0, host_pick);
    /* the host's machine: its own pick, not the guest's */
    T_ASSERT(G_IsEntitySelected(client, host_pick));
    T_ASSERT(!G_IsEntitySelected(client, guest_pick));
    /* the guest's machine: its own pick, and its snapshot draws only that unit's selection circle */
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    T_ASSERT(G_IsEntitySelected(client, guest_pick));
    T_ASSERT(!G_IsEntitySelected(client, host_pick));
    state = guest_pick->s;
    globals.CustomizeEntity(0, guest_pick, &state);
    T_ASSERT(state.renderfx & RF_SELECTED);
    state = host_pick->s;
    globals.CustomizeEntity(0, host_pick, &state);
    T_ASSERT(!(state.renderfx & RF_SELECTED));
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    /* the player's script sees both machines' selections (IsUnitSelected, GroupEnumUnitsSelected) */
    T_ASSERT(host_pick->selected & G_PlayerSelectionMask(0));
    T_ASSERT(guest_pick->selected & G_PlayerSelectionMask(0));
    /* the guest leaves: its selection goes with it, the host's stays */
    globals.ClientView(clent, 1, CLIENT_VIEW_GONE);
    T_ASSERT(!(guest_pick->selected & G_PlayerSelectionMask(0)));
    T_ASSERT(G_IsEntitySelected(client, host_pick));
}

TEST(wc3_shared_views, each_machine_pans_its_own_camera) {
    edict_t *clent = tsv_world();
    gameClient_t *client = clent->client;

    tsv_pan(clent, 1, 1000, 800);
    tsv_pan(clent, 0, -500, -300);
    T_EQ(client->camera.state.position.x, -500);
    T_EQ(client->camera.state.position.y, -300);
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    T_EQ(client->camera.state.position.x, 1000);
    T_EQ(client->camera.state.position.y, 800);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    T_EQ(client->camera.state.position.x, -500);
}

/* What moves the camera with no machine acting (a script's SetCameraPosition, a cinematic) moves every machine's; a
 * script that only shakes the camera leaves each machine looking where it was. */
TEST(wc3_shared_views, a_script_camera_reaches_every_machine) {
    edict_t *clent = tsv_world();
    gameClient_t *client = clent->client;

    tsv_pan(clent, 1, 1000, 800);
    tsv_pan(clent, 0, -500, -300);
    G_ClientSetCameraPosition(clent, &(vec2_t){ 2000, 1500 }); /* the map script, at rest */
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    T_EQ(client->camera.state.position.x, 2000);
    T_EQ(client->camera.state.position.y, 1500);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    tsv_pan(clent, 1, 100, 200);
    client->camera.noise[CAMERA_NOISE_TARGET].magnitude = 5; /* CameraSetTargetNoise, at rest */
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    T_EQ(client->camera.state.position.x, 100);
    T_EQ(client->camera.noise[CAMERA_NOISE_TARGET].magnitude, 5);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    T_EQ(client->camera.state.position.x, 2000); /* the guest's pan never reached the host */
}

/* The frame's camera pass (G_RunClients through G_RunFrame) moves each machine's camera on its own. */
TEST(wc3_shared_views, the_frame_runs_each_machines_camera) {
    edict_t *clent = tsv_world();
    gameClient_t *client = clent->client;

    tsv_pan(clent, 1, 1000, 800);
    tsv_pan(clent, 0, -500, -300);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    level.started = level.scriptsStarted = false;
    T_EQ(client->ps.vieworigin.x, -500);
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    T_EQ(client->ps.vieworigin.x, 1000);
    T_EQ(client->ps.vieworigin.y, 800);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
}
#endif
