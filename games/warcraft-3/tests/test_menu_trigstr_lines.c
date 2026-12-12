/* The menu reads war3map.wts itself (map names and descriptions in the map list and on the loading screen), and it ran
 * a string's lines together as the game's reader did: 1.29.2 keeps each line break and blank line between "{" and "}"
 * (Sheep Tag 8.0's eight-line credits, t_trigstr_lines.c). */
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "../menu/menu_local.h"

static handle_t mtl_alloc(long size) { return calloc(1u, (size_t)size); }
static void mtl_free(handle_t ptr) { free(ptr); }

TEST(menu_trigstr_lines, a_map_string_keeps_its_line_breaks_and_blank_lines) {
    menuImport_t saved = mi;
    char wts[] = "STRING 1\r\n{\r\nA map for\r\ntwo players.\r\n\r\nHave fun.\r\n}\r\n\r\nSTRING 2\n{\nName\n}\n";
    mapInfo_t info;
    char out[128];

    memset(&mi, 0, sizeof(mi));
    mi.MemAlloc = mtl_alloc;
    mi.MemFree = mtl_free;
    memset(&info, 0, sizeof(info));
    UI_ParseTrigStrings(wts, &info);
    UI_ResolveMapInfoString(&info, "TRIGSTR_001", out, sizeof(out));
    T_STREQ(out, "A map for\r\ntwo players.\r\n\r\nHave fun.");
    UI_ResolveMapInfoString(&info, "TRIGSTR_002", out, sizeof(out));
    T_STREQ(out, "Name");
    UI_FreeMapInfo(&info);
    mi = saved;
}
