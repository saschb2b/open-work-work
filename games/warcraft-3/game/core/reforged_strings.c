/* Reforged's campaign names a few texts that only its own list has. The classic list stays the one in use, because the
 * classic interface is made for its words (docs/games/warcraft-3/reforged-art.md#the-campaign). */
#include "reforged_strings.h"
#include "../g_local.h"
#include <ctype.h>

bool G_FindListedString(cstring_t list, cstring_t key, string_t out, uint32_t out_size) {
    size_t const len = strlen(key);
    for (cstring_t p = list; len && (p = strstr(p, key)); p += len) {
        if ((p != list && !isspace((unsigned char)p[-1])) || !isspace((unsigned char)p[len])) continue;
        cstring_t const start = p + len + strspn(p + len, " \t");
        size_t const size = *start == '"' ? strcspn(start + 1, "\"\r\n") : 0;
        if (*start != '"') continue;
        snprintf(out, out_size, "%.*s", (int)size, start + 1);
        return true;
    }
    return false;
}

bool G_ReforgedString(cstring_t key, string_t out, uint32_t out_size) {
    static string_t list; /* kept: a leaderboard asks for its words again at every change */
    /* The setting can change between two maps, and off reads no file of Reforged's. */
    if (!atoi(gi.CvarString("r_reforged_groups", "0"))) return false;
    if (key[strspn(key, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")] || !strchr(key, '_')) return false;
    if (!list) {
        uint32_t size = 0;
        void *file = Game_ReadFile("_hd\\UI\\FrameDef\\GlobalStrings.fdf", &size);
        if (!file || !(list = gi.MemAlloc(size + 1))) return false;
        memcpy(list, file, size);
        list[size] = '\0';
        gi.MemFree(file);
    }
    return list && G_FindListedString(list, key, out, out_size);
}
