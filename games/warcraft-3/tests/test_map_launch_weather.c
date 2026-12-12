/*
 * test_map_launch_weather.c - a map's weather, launched through SV_Map (docs/games/warcraft-3/weather.md). Launch-weather
 * has stock (2)EchoIsles.w3x's shape: war3map.w3i names the global weather RAlr, war3map.w3r's region RLlr, and its
 * script creates and enables each as World Editor writes them (main, CreateRegions). Retail 1.29.2 draws only the
 * weather the script creates: its game never opens war3map.w3r, and a 1.29.2 trace of EchoIsles with another rawcode
 * in main than in war3map.w3i drew no weather of the w3i's. So each effect exists once, the script's.
 */
#include "client/client.h"
#include "server/server.h"
#include "shared/test.h"

bool G_TestLaunchedPlayer(uint32_t number, uint32_t *controller, bool *melee_ai);
uint32_t G_TestWeatherEffects(uint32_t effect_id);

TEST(process_map_launch, weather_map_runs_each_effect_once_from_its_script) {
    uint32_t controller = ~0u;
    bool ai = true;

    T_ASSERT(!svs.lobby.active);
    SV_Map("Maps/Launch-weather.w3x");
    T_EQ(sv.state, ss_game);
    T_ASSERT(G_TestLaunchedPlayer(0, &controller, &ai)); /* config() and main() ran without a script error */
    T_EQ(G_TestWeatherEffects(MAKEFOURCC('R', 'A', 'l', 'r')), 1);
    T_EQ(G_TestWeatherEffects(MAKEFOURCC('R', 'L', 'l', 'r')), 1);
}
