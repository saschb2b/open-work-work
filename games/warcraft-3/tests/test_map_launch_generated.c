/*
 * test_map_launch_generated.c - a map whose whole script the map editor wrote, launched through SV_Map
 * (docs/editor/map-script.md). Launch-generated is the map File > New Map makes from the editor's fixture data with a
 * Footman, a region and a camera put in as the palettes put them, saved with no script pasted: maptool -jassgen -save
 * writes war3map.j from the map's files and its default trigger as the editor's save does
 * (test_editor_mapscript.c saves a map of its own through the same generator from the editor). The game creates what the script names: the map's
 * units are not read from war3mapUnits.doo here (wc3_load_units_from_map_data is 0), so the Footman is the script's.
 */
#include "client/client.h"
#include "server/server.h"
#include "shared/test.h"

bool G_TestLaunchedPlayer(uint32_t number, uint32_t *controller, bool *melee_ai);
bool G_TestPlacedUnit(uint32_t class_id, uint32_t *owner, uint32_t *resources);
bool G_TestProbeMapScript(cstring_t src);

/* The region and the camera as the script's globals hold them after main(), and the trigger InitCustomTriggers made. */
static char const generated_probe[] =
    "function TestProbe takes nothing returns nothing\n"
    "    call BJassAssert(gg_rct_Region_000 != null, \"CreateRegions made the region\")\n"
    "    call BJassAssert(GetRectMinX(gg_rct_Region_000) == -64.0, \"the region's left edge\")\n"
    "    call BJassAssert(GetRectMaxY(gg_rct_Region_000) == 64.0, \"the region's top edge\")\n"
    "    call BJassAssert(gg_cam_Camera_001 != null, \"CreateCameras made the camera\")\n"
    "    call BJassAssert(%s != null, \"InitCustomTriggers made the default trigger\")\n"
    "endfunction\n";

static void expect_generated_map_plays(cstring_t map, cstring_t trigger) {
    uint32_t owner = ~0u, resources = ~0u, controller = ~0u;
    bool ai = true;
    char probe[sizeof(generated_probe) + 64];

    T_ASSERT(!svs.lobby.active);
    Cvar_Set("wc3_load_units_from_map_data", "0"); /* the units are the script's, as in a World Editor map */
    SV_Map(map);
    T_EQ(sv.state, ss_game);
    T_ASSERT(G_TestLaunchedPlayer(0, &controller, &ai)); /* config() and main() ran without a script error */
    T_EQ(controller, 0); /* MAP_CONTROL_USER, from InitCustomPlayerSlots */
    T_ASSERT(G_TestPlacedUnit(MAKEFOURCC('h', 'f', 'o', 'o'), &owner, &resources));
    T_EQ(owner, 0);
    snprintf(probe, sizeof(probe), generated_probe, trigger);
    T_ASSERT(G_TestProbeMapScript(probe));
    T_ASSERT(!G_TestProbeMapScript("function TestProbe takes nothing returns nothing\n"
                                   "    call BJassAssert(gg_rct_Region_000 == null, \"the probe fails when wrong\")\n"
                                   "endfunction\n"));
}

/* Each edition's default trigger is named by its World Editor strings, so the script's global is too. */
TEST(process_map_launch, generated_roc_script_creates_the_placed_unit_region_and_camera) {
    expect_generated_map_plays("Maps/Launch-generated.w3m", "gg_trg_Nahkampf_Initialisierung_R");
}

TEST(process_map_launch, generated_tft_script_creates_the_placed_unit_region_and_camera) {
    expect_generated_map_plays("Maps/Launch-generated.w3x", "gg_trg_Nahkampf_Initialisierung_X");
}
