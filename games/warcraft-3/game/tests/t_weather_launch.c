#ifdef BZ_TESTS
/*
 * t_weather_launch.c - the launched map's weather asked from a test (games/warcraft-3/tests/test_map_launch_weather.c,
 * docs/games/warcraft-3/weather.md): how many effects of one rawcode the map's start registered, enabled.
 */
#include "../g_local.h"

uint32_t G_TestWeatherEffects(uint32_t effect_id) {
    uint32_t count = 0;
    FOR_LOOP(i, MAX_WEATHER_EFFECTS) count += level.weather_effects[i].inuse && level.weather_effects[i].enabled &&
        level.weather_effects[i].effect_id == effect_id;
    return count;
}
#endif
