/*
 * t_cinefilter_mask_alpha.c -- 1.29.2 draws a cinematic filter at its authored alpha whether or not its texture has
 * an alpha channel (#891). Measured 2026-12-13 at 800x600 (probes bl1 and bl2, BLEND, white at alpha 255): Battleships
 * Crossfire's BSCFX.blp (a JPEG BLP, alphaBits 9, its alpha band 255) and war3mapMap.blp drew fully opaque with
 * alphaBits 0, 8 and 9 alike, and DreamFilter_Mask (alphaBits 8, its band 0 to 228) lightened each world pixel by its
 * own alpha, not half of it. Ours halved the alpha of every filter whose header declared alpha, so BSCFX showed as a
 * pale, see-through overlay.
 */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "jass/jass.h"

void setup_test_world(void);
bool run_test_jass(cstring_t script);

static void cma_set_paused(bool paused) { (void)paused; }
static void cma_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void cma_unicast(edict_t *ent) { (void)ent; }

/* solid_white.blp is a BLP2 declaring 8 alpha bits, as DreamFilter_Mask and BSCFX declare theirs. */
static char const cma_script[] =
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function fade takes nothing returns nothing\n"
    " call SetCineFilterTexture(\"TestUI\\\\Textures\\\\solid_white.blp\")\n"
    " call SetCineFilterBlendMode(BLEND_MODE_BLEND)\n"
    " call SetCineFilterStartColor(255, 255, 255, 255)\n"
    " call SetCineFilterEndColor(255, 255, 255, 255)\n"
    " call SetCineFilterDuration(0)\n"
    " call DisplayCineFilter(true)\n"
    "endfunction\n";

TEST(wc3_cinefilter_mask_alpha, a_texture_with_alpha_keeps_the_authored_alpha) {
    void (*old_paused)(bool) = gi.SetPaused;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    setup_test_world();
    gi.SetPaused = cma_set_paused; gi.Write = cma_write; gi.unicast = cma_unicast;
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, g_edicts[i].client = game.clients + i;
    G_SetClientConnected(g_edicts, true);
    G_SetClientConnected(g_edicts + 1, true);
    T_ASSERT(run_test_jass(cma_script));
    jass_callbyname(level.vm, "fade", false);
    level.started = true;
    level.scriptsStarted = true;
    globals.RunFrame();
    T_ASSERT(game.clients[0].ps.cinefilter_image != 0);
    T_EQ(game.clients[0].ps.cinefilter_color.a, 255);

    level.cinefilter.displayed = false;
    G_SetClientConnected(g_edicts, false);
    G_SetClientConnected(g_edicts + 1, false);
    level.started = false;
    level.scriptsStarted = false;
    gi.SetPaused = old_paused; gi.Write = old_write; gi.unicast = old_unicast;
}
#endif
