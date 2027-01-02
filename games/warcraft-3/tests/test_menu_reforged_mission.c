/* test_menu_reforged_mission.c - which map a campaign mission plays: with fs_reforged on Reforged's own, by the classic
 * name, and the classic one where the install has none (docs/games/warcraft-3/reforged-art.md#the-campaign). */
#include <string.h>
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/reforged_mission.h"

static cstring_t mrm_on;
static cstring_t mrm_cvar(cstring_t name, cstring_t fallback) { return strcmp(name, "fs_reforged") ? fallback : mrm_on; }
static int mrm_read(cstring_t name, void **buf) {
    static char map[] = "map";
    bool const has = !strcmp(name, "Campaign\\Reforged\\ROC\\Human01.w3x") ||
        !strcmp(name, "Campaign\\Reforged\\TFT\\NightElfX01.w3x");
    *buf = has ? map : NULL;
    return has ? 3 : -1;
}
static void mrm_free(void *buf) { (void)buf; }
static void mrm_print(cstring_t format, ...) { (void)format; }

TEST(menu_reforged_mission, the_switch_picks_the_map) {
    menuImport_t const saved = mi;
    PATHSTR map;
    mi.Cvar_String = mrm_cvar, mi.FS_ReadFile = mrm_read, mi.FS_FreeFile = mrm_free, mi.Printf = mrm_print;
    mrm_on = "0";
    UI_MissionMap("Maps\\Campaign\\Human01.w3m", map, sizeof(map));
    T_STREQ(map, "Maps\\Campaign\\Human01.w3m");
    mrm_on = "1";
    UI_MissionMap("Maps\\Campaign\\Human01.w3m", map, sizeof(map));
    T_STREQ(map, "Campaign\\Reforged\\ROC\\Human01.w3x");
    UI_MissionMap("Maps\\FrozenThrone\\Campaign\\NightElfX01.w3x", map, sizeof(map));
    T_STREQ(map, "Campaign\\Reforged\\TFT\\NightElfX01.w3x");
    UI_MissionMap("Maps\\Campaign\\Tutorial01.w3m", map, sizeof(map));
    T_STREQ(map, "Maps\\Campaign\\Tutorial01.w3m");
    mi = saved;
}
