#ifdef BZ_TESTS
/* BlzChangeMinimapTerrainTex: swaps the gameplay minimap's background image via
 * gi.ImageIndex and emits it on the FT_MINIMAP proxy frame without altering the
 * wire layout. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

static uiFrame_t mmtex_captured;
static bool mmtex_saw_minimap;

static void mmtex_write(pfWriteType_t type, void const *value) {
    if (type == PF_UIFRAME) {
        uiFrame_t const *f = (uiFrame_t const *)value;
        if (f->flags.type == FT_MINIMAP) {
            mmtex_captured = *f;
            mmtex_saw_minimap = true;
        }
    }
}

static void mmtex_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_blz_minimap_tex, change_minimap_terrain_tex_sets_frame_image_and_invalidates_console) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    uint32_t expected_index;

    reset_entities();
    setup_test_world();
    game.clients[0].connected = true;
    game.clients[0].resourcebar.gold = 100;
    expected_index = GI_ImageIndex(&gi, "war3mapImported\\TSXMinimap.blp");
    T_ASSERT(expected_index != 0);

    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  boolean ok_swap = false\n"
        "  boolean ok_empty = true\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ok_swap = BlzChangeMinimapTerrainTex(\"war3mapImported\\\\TSXMinimap.blp\")\n"
        "  set ok_empty = BlzChangeMinimapTerrainTex(\"\")\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(ok_swap, \"BlzChangeMinimapTerrainTex valid path\")\n"
        "  call BJassAssert(not ok_empty, \"BlzChangeMinimapTerrainTex empty path\")\n"
        "endfunction\n"));
    jass_callbyname(level.vm, "verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    /* Connected client console must be marked dirty so the updated FT_MINIMAP resends. */
    T_EQ(game.clients[0].resourcebar.gold, -1);

    mmtex_saw_minimap = false;
    memset(&mmtex_captured, 0, sizeof(mmtex_captured));
    gi.Write = mmtex_write;
    gi.unicast = mmtex_unicast;
    UI_WriteMinimapFrame();
    gi.Write = old_write;
    gi.unicast = old_unicast;

    T_ASSERT(mmtex_saw_minimap);
    T_EQ(mmtex_captured.tex.index, expected_index);
}
#endif
