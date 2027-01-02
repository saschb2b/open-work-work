/* The campaign screen lists the classic missions. Reforged has the same ones under the same file names, in a folder for
 * each of the two games (docs/games/warcraft-3/reforged-art.md#the-campaign). */
#include "menu_local.h"
#include "reforged_mission.h"

void UI_MissionMap(cstring_t map_path, string_t out, uint32_t out_size) {
    static struct { cstring_t classic, reforged; } const folders[] = {
        { "Maps\\Campaign\\", "Campaign\\Reforged\\ROC\\" },
        { "Maps\\FrozenThrone\\Campaign\\", "Campaign\\Reforged\\TFT\\" },
    };
    cstring_t const on = mi.Cvar_String("fs_reforged", "0");
    if (on && atoi(on)) FOR_LOOP(i, sizeof(folders) / sizeof(*folders)) {
        size_t const len = strlen(folders[i].classic);
        void *map = NULL;
        if (strncasecmp(map_path, folders[i].classic, len)) continue;
        cstring_t const name = map_path + len, dot = strrchr(name, '.');
        snprintf(out, out_size, "%s%.*s.w3x", folders[i].reforged, (int)(dot ? dot - name : (ptrdiff_t)strlen(name)), name);
        if (mi.FS_ReadFile(out, &map) > 0 && map) {
            mi.FS_FreeFile(map);
            return;
        }
        mi.Printf("Reforged campaign: no %s, playing %s\n", out, map_path);
    }
    snprintf(out, out_size, "%s", map_path);
}
