/*
 * t_dialog_light.c -- 1.29.2 lights the world behind a script dialog as at noon, whatever its clock says. Measured
 * 2026-12-13 on flat ground with fog and mask off (probes nltm, nltd, nltu, nlt0, nlt12; 1280x800 PNG): with Lordaeron's
 * and Dalaran's day-night models held at midnight the ground read (25,59,29) and (21,49,24), and under DialogDisplay
 * (29,41,14) in every probe, which is noon's (76,106,35) dimmed to 0.38; the clock kept its moon. Ours dimmed the night
 * light instead, (7,17,9). Fight Of Characters 9.1a opens on its Kills For Win dialog at night, where retail's blue pool
 * of light turned grey and ours stayed blue and dark.
 */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "jass/jass.h"

void setup_test_world(void);
bool run_test_jass(cstring_t script);

static void dl_set_paused(bool paused) { (void)paused; }
static void dl_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void dl_unicast(edict_t *ent) { (void)ent; }

static char const dl_script[] =
    "globals\n"
    " dialog route = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    " set route = DialogCreate()\n"
    " call DialogAddButton(route, \"20 Kill\", 0)\n"
    "endfunction\n"
    "function show takes nothing returns nothing\n"
    " call DialogDisplay(Player(0), route, true)\n"
    "endfunction\n"
    "function hide takes nothing returns nothing\n"
    " call DialogDisplay(Player(0), route, false)\n"
    "endfunction\n";

static void dl_frame(void) {
    level.started = true;
    level.scriptsStarted = true;
    globals.RunFrame();
}

static uint16_t dl_phase(float hours) { return (uint16_t)lroundf(hours / 24.0f * (float)USHRT_MAX); }

/* Player 0 and player 1 connected (two, so the dialog does not pause and frames run), the clock held at 21:00. */
TEST(wc3_dialog_light, a_dialog_lights_its_players_world_as_at_noon) {
    void (*old_paused)(bool) = gi.SetPaused;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    struct playerState_s const *ps0 = &game.clients[0].ps, *ps1 = &game.clients[1].ps;

    setup_test_world();
    gi.SetPaused = dl_set_paused; gi.Write = dl_write; gi.unicast = dl_unicast;
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, g_edicts[i].client = game.clients + i;
    G_SetClientConnected(g_edicts, true);
    G_SetClientConnected(g_edicts + 1, true);
    T_ASSERT(run_test_jass(dl_script));
    T_FEQ(game.constants.gameDayHours, 24.0f, 0.001f);
    G_SetTimeOfDay(21.0f);
    G_SuspendTimeOfDay(true);
    dl_frame();
    T_EQ(ps0->stats[UI_PLAYERSTAT_ENV_PHASE], dl_phase(21.0f));
    T_EQ(ps0->stats[UI_PLAYERSTAT_LIGHT_PHASE], dl_phase(21.0f));

    /* At once, as a single-player game pauses on the same call; the clock keeps the night. */
    jass_callbyname(level.vm, "show", false);
    T_EQ(ps0->stats[UI_PLAYERSTAT_LIGHT_PHASE], dl_phase(12.0f));
    T_EQ(ps0->stats[UI_PLAYERSTAT_ENV_PHASE], dl_phase(21.0f));
    T_EQ(ps1->stats[UI_PLAYERSTAT_LIGHT_PHASE], dl_phase(21.0f));
    dl_frame();
    T_EQ(ps0->stats[UI_PLAYERSTAT_LIGHT_PHASE], dl_phase(12.0f));
    T_EQ(ps0->stats[UI_PLAYERSTAT_ENV_PHASE], dl_phase(21.0f));
    T_EQ(ps1->stats[UI_PLAYERSTAT_LIGHT_PHASE], dl_phase(21.0f));

    jass_callbyname(level.vm, "hide", false);
    T_EQ(ps0->stats[UI_PLAYERSTAT_LIGHT_PHASE], dl_phase(21.0f));
    dl_frame();
    T_EQ(ps0->stats[UI_PLAYERSTAT_LIGHT_PHASE], dl_phase(21.0f));

    G_SuspendTimeOfDay(false);
    G_SetClientConnected(g_edicts, false);
    G_SetClientConnected(g_edicts + 1, false);
    level.started = false;
    level.scriptsStarted = false;
    gi.SetPaused = old_paused; gi.Write = old_write; gi.unicast = old_unicast;
}
#endif
