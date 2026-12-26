/* save_names.h - what a save is called (docs/games/warcraft-3/automatic-saves.md, issue #2968). For the game, which
 * writes and lists the saves, and the main menu, which lists them.
 *
 * A save the player gives no other name is the map and the moment, "Human02_2026-12-26_14-35-12", as in 1.29.2. One the
 * game makes by itself has a mark before that, "~Human02_2026-12-26_14-35-12", and both lists show it as
 * "Automatic: Human02_2026-12-26_14-35-12". Only a name with the mark and the moment is an automatic save, so nothing a
 * player saved is ever counted, listed or deleted as one. */
#ifndef WC3_SAVE_NAMES_H
#define WC3_SAVE_NAMES_H

#include "common/shared.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#endif
#include <time.h>

#define WC3_AUTOSAVE_MARK '~' // the first letter of an automatic save's name; the Save Game panel takes it off a typed one
#define WC3_AUTOSAVE_KEPT 3 // automatic saves kept, the newest of all maps: 15 to 45 minutes back, 10 to 20 MB together
#define WC3_AUTOSAVE_LABEL "Automatic: " // before its name in both lists, instead of the mark

/* "<map>_YYYY-MM-DD_HH-MM-SS" from the map's file, not its localized title. The moment stays whole: without a map, or
 * with one too long for `size`, it is the name. */
static inline void WC3_SaveName(string_t out, uint32_t size, cstring_t map_path, struct tm const *local) {
    cstring_t base = map_path, dot;
    char moment[32];
    if (!local || !strftime(moment, sizeof(moment), "%Y-%m-%d_%H-%M-%S", local)) {
        snprintf(out, size, "Save Game");
        return;
    }
    for (cstring_t p = base; *p; p++)
        if (*p == '/' || *p == '\\') base = p + 1;
    dot = strrchr(base, '.');
    size_t const length = dot && dot > base ? (size_t)(dot - base) : strlen(base);
    if (!length || length + 1 + strlen(moment) >= size) snprintf(out, size, "%s", moment);
    else snprintf(out, size, "%.*s_%s", (int)length, base, moment);
}

/* Whether the game made the save `name` by itself. */
static inline bool WC3_SaveIsAutomatic(cstring_t name) {
    static char const moment[] = "0000-00-00_00-00-00"; /* 0 stands for any digit */
    size_t const length = strlen(name), size = sizeof(moment) - 1;
    if (name[0] != WC3_AUTOSAVE_MARK || length <= size) return false;
    FOR_LOOP(i, size) {
        char const c = name[length - size + i];
        if (moment[i] == '0' ? !isdigit((unsigned char)c) : c != moment[i]) return false;
    }
    return true;
}

/* What a player typed as a save's name, without the mark, so that their save never counts as an automatic one. */
static inline cstring_t WC3_TypedSaveName(cstring_t typed) {
    while (*typed == WC3_AUTOSAVE_MARK || *typed == ' ') typed++;
    return typed;
}

/* What a list shows for the save `name`. */
static inline void WC3_SaveLabel(string_t out, uint32_t size, cstring_t name) {
    if (WC3_SaveIsAutomatic(name)) snprintf(out, size, WC3_AUTOSAVE_LABEL "%s", name + 1);
    else snprintf(out, size, "%s", !strcasecmp(name, "quick") ? "Quick Save" : name);
}

#endif
