/*
 * t_dialog_dim.c -- 1.29.2 darkens the world behind a script dialog (#835). Measured 2026-12-13 (probes tod12 and
 * dlg1 on flat Lordaeron ground at noon, 800x600 PNG): with DialogDisplay up, every world pixel was 0.38 to 0.39 of
 * its value without it, the HUD and the minimap unchanged. BK's Gem TD v4.0 opens on its difficulty and mode dialogs,
 * so its terrain looked 2.5 times brighter in ours than in retail. The Game Menu, Quests and the Log dim alike (#922,
 * probes qm1 and qm2); the chat entry box does not, nor PauseGame(true), nor the Game Menu over a PauseGame (dlg2).
 */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "jass/jass.h"

void setup_test_world(void);
bool run_test_jass(cstring_t script);

static void dd_set_paused(bool paused) { (void)paused; }
static void dd_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void dd_unicast(edict_t *ent) { (void)ent; }

static char const dd_script[] =
    "globals\n"
    " dialog route = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    " set route = DialogCreate()\n"
    " call DialogAddButton(route, \"Classic\", 0)\n"
    "endfunction\n"
    "function show takes nothing returns nothing\n"
    " call DialogDisplay(Player(0), route, true)\n"
    "endfunction\n"
    "function hide takes nothing returns nothing\n"
    " call DialogDisplay(Player(0), route, false)\n"
    "endfunction\n"
    "function fade takes nothing returns nothing\n"
    " call SetCineFilterTexture(\"ReplaceableTextures\\\\CameraMasks\\\\White_mask.blp\")\n"
    " call SetCineFilterStartColor(255, 255, 255, 100)\n"
    " call SetCineFilterEndColor(255, 255, 255, 100)\n"
    " call DisplayCineFilter(true)\n"
    "endfunction\n";

static bool dd_dimmed(uint32_t player) {
    struct playerState_s const *ps = &game.clients[player].ps;
    return ps->cinefilter_color.r == 0 && ps->cinefilter_color.g == 0 && ps->cinefilter_color.b == 0 &&
        ps->cinefilter_color.a == WC3_DIALOG_DIM_ALPHA && ps->cinefilter_blendmode == BLEND_MODE_BLEND &&
        !ps->cinefilter_image;
}

static void dd_frame(void) {
    level.started = true;
    level.scriptsStarted = true;
    globals.RunFrame();
}

/* Player 0 and player 1 connected (two, so the dialog does not pause and frames run), the natives compiled. */
TEST(wc3_dialog_dim, a_shown_dialog_darkens_only_its_players_world) {
    void (*old_paused)(bool) = gi.SetPaused;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    setup_test_world();
    gi.SetPaused = dd_set_paused; gi.Write = dd_write; gi.unicast = dd_unicast;
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, g_edicts[i].client = game.clients + i;
    G_SetClientConnected(g_edicts, true);
    G_SetClientConnected(g_edicts + 1, true);
    T_ASSERT(run_test_jass(dd_script));
    dd_frame();
    T_EQ(game.clients[0].ps.cinefilter_color.a, 0);

    /* At once, as a single-player game pauses on the same call and runs no frame after it. */
    jass_callbyname(level.vm, "show", false);
    T_ASSERT(dd_dimmed(0));
    T_EQ(game.clients[1].ps.cinefilter_color.a, 0);
    dd_frame();
    T_ASSERT(dd_dimmed(0));
    T_EQ(game.clients[1].ps.cinefilter_color.a, 0);

    /* A map's own filter stays what the player sees. */
    jass_callbyname(level.vm, "fade", false);
    dd_frame();
    T_EQ(game.clients[0].ps.cinefilter_color.r, 255);
    T_EQ(game.clients[0].ps.cinefilter_color.a, 100);
    level.cinefilter.displayed = false;

    jass_callbyname(level.vm, "hide", false);
    T_EQ(game.clients[0].ps.cinefilter_color.a, 0);
    dd_frame();
    T_EQ(game.clients[0].ps.cinefilter_color.a, 0);

    /* The Game Menu, Quests and the Log pause through the client's modal signal and dim the same way (#922). */
    G_SetClientModal(g_edicts, WC3_MODAL_CLIENT, true);
    T_ASSERT(dd_dimmed(0));
    dd_frame();
    T_ASSERT(dd_dimmed(0));
    T_EQ(game.clients[1].ps.cinefilter_color.a, 0);
    G_SetClientModal(g_edicts, WC3_MODAL_CLIENT, false);
    T_EQ(game.clients[0].ps.cinefilter_color.a, 0);

    /* Under PauseGame(true) 1.29.2's Game Menu dimmed nothing (probe dlg2). */
    G_SetScriptPaused(true);
    G_SetClientModal(g_edicts, WC3_MODAL_CLIENT, true);
    T_EQ(game.clients[0].ps.cinefilter_color.a, 0);
    G_SetClientModal(g_edicts, WC3_MODAL_CLIENT, false);
    G_SetScriptPaused(false);

    G_SetClientConnected(g_edicts, false);
    G_SetClientConnected(g_edicts + 1, false);
    level.started = false;
    level.scriptsStarted = false;
    gi.SetPaused = old_paused; gi.Write = old_write; gi.unicast = old_unicast;
}
#endif
