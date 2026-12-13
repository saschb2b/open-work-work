/*
 * ed_recent.c - the recent maps (ed_recent.h, docs/editor/recent-maps.md). World Editor 1.29.2 lists the last maps
 * at the foot of its File menu, and its file dialog shows the maker's own folder. The editor's Open is a list of
 * every map the game can start, which began with the install's two hundred, so the map saved a minute ago had to be
 * found with the filter. The last maps opened or saved under a name are kept here, listed below the File menu's items
 * and first in Open's list, and the maps of the user's own folder come before the install's.
 *
 * The list lives in the cvars ed_recent_0 to _7 of the user's config, set through the console (seta) and written at
 * once: the editor's host writes no config when it closes.
 */
#include "ed_recent.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#define ED_RECENT_CVAR 24                      // bytes; "ed_recent_7" and its end, with room
#define ED_RECENT_CMD (2 * MAX_PATHLEN + 64)   // bytes; seta, the cvar and a path with every character escaped
#define ED_RECENT_PROBE "Maps\\_.w3x"          /* a map path whose place in the user's folder gives that folder */

static struct {
    PATHSTR maps[ED_RECENT]; /* game paths, the most recent first */
    uint32_t count;
} ed_rc;

void Ed_RecentLoad(void) {
    ed_rc.count = 0;
    FOR_LOOP(i, ED_RECENT) {
        char name[ED_RECENT_CVAR];
        snprintf(name, sizeof(name), "ed_recent_%u", i);
        cstring_t const path = ed.ei.CvarString(name, "");
        if (*path && strlen(path) < sizeof(PATHSTR)) snprintf(ed_rc.maps[ed_rc.count++], sizeof(PATHSTR), "%s", path);
    }
}

/* The list into its cvars, an empty one for each place past its end. The console reads \" and \\ inside quotes as a
 * quote and a backslash, so a path's are written that way. InsertText puts a line before what waits, so the write
 * goes in first and the cvars before it. A frame-limited run is a test or a diagnostic and leaves the user's config
 * as it is, as the game's own quit does. TODO: two lists made within one frame (a script opening two maps in one
 * line) reach the console newest first, so the config keeps the older until the next map is opened; the import has
 * no call that appends to the command buffer, and the list here stays right. */
static void Ed_RecentStore(void) {
    if (atoi(ed.ei.CvarString("com_frame_limit", "0")) <= 0) ed.ei.InsertText("writeconfig\n");
    FOR_LOOP(i, ED_RECENT) {
        char cmd[ED_RECENT_CMD];
        size_t n = (size_t)snprintf(cmd, sizeof(cmd), "seta ed_recent_%u \"", i);
        for (cstring_t p = i < ed_rc.count ? ed_rc.maps[i] : ""; *p; p++) {
            if (*p == '"' || *p == '\\') cmd[n++] = '\\';
            cmd[n++] = *p;
        }
        snprintf(cmd + n, sizeof(cmd) - n, "\"\n");
        ed.ei.InsertText(cmd);
    }
}

/* The path first, the others after it as they were, without the place it had (in either case: the game finds a map
 * by any) and without the ninth. */
bool Ed_RecentAdd(cstring_t path) {
    PATHSTR next[ED_RECENT];
    uint32_t n = 0;
    if (!*path || strlen(path) >= sizeof(PATHSTR)) return true;
    snprintf(next[n++], sizeof(PATHSTR), "%s", path);
    FOR_LOOP(i, ed_rc.count)
        if (n < ED_RECENT && strcasecmp(ed_rc.maps[i], path)) memcpy(next[n++], ed_rc.maps[i], sizeof(PATHSTR));
    memcpy(ed_rc.maps, next, n * sizeof(PATHSTR)), ed_rc.count = n;
    Ed_RecentStore();
    return true;
}

uint32_t Ed_RecentCount(void) { return ed_rc.count; }
cstring_t Ed_RecentPath(uint32_t i) { return ed_rc.maps[i]; }

/* A click opens the map as Open does, with the question first when the open map has changes. One that is gone
 * stays listed and says so when it is opened (WESTRING_ERROR_CANTOPEN). */
void Ed_RecentMenu(float row) {
    nk_layout_row_dynamic(ed.nk, row, 1);
    FOR_LOOP(i, ed_rc.count) {
        if (!nk_menu_item_label(ed.nk, ed_rc.maps[i], NK_TEXT_LEFT)) continue;
        snprintf(ed.pending, sizeof(ed.pending), "%s", ed_rc.maps[i]);
        Ed_Ask(AFTER_OPEN);
        return; /* opening it reorders the list */
    }
}

/* Whether a disk path lies in the folder root (its first len bytes), a slash of either kind and a letter of either
 * case the same: the two come from different joins of the same folders. */
static bool Ed_RecentUnder(cstring_t disk, cstring_t root, size_t len) {
    FOR_LOOP(i, len) {
        char const a = disk[i] == '\\' ? '/' : (char)tolower((unsigned char)disk[i]);
        char const b = root[i] == '\\' ? '/' : (char)tolower((unsigned char)root[i]);
        if (!a || a != b) return false;
    }
    return len > 0;
}

void Ed_RecentOrder(PATHSTR *maps, uint32_t count) {
    enum { TAKEN, USER, REST, GROUPS }; /* a path's group until it is put in its place */
    PATHSTR *old = count ? malloc(count * sizeof(*old)) : NULL, root, disk;
    uint8_t *group = count ? malloc(count) : NULL;
    uint32_t n = 0;
    if (!old || !group) {
        if (count) fprintf(stderr, "editor: out of memory to order %u maps; Open lists them as the game does\n", count);
        free(old), free(group);
        return;
    }
    /* the user's Maps folder: where a probe path would be saved, up to its last slash */
    bool const home = ed.ei.FS_UserMapPath(ED_RECENT_PROBE, root, sizeof(root));
    cstring_t const back = home ? strrchr(root, '\\') : NULL, fore = home ? strrchr(root, '/') : NULL;
    size_t const len = back > fore ? (size_t)(back - root) + 1 : fore ? (size_t)(fore - root) + 1 : 0;
    if (!len) fprintf(stderr, "editor: the user's map folder is not known; Open lists its maps among the others\n");
    memcpy(old, maps, count * sizeof(*old));
    FOR_LOOP(i, count)
        group[i] = ed.ei.FS_LoosePath(old[i], disk, sizeof(disk)) && Ed_RecentUnder(disk, root, len) ? USER : REST;
    FOR_LOOP(r, ed_rc.count) FOR_LOOP(i, count) {
        if (group[i] == TAKEN || strcasecmp(old[i], ed_rc.maps[r])) continue;
        memcpy(maps[n++], old[i], sizeof(PATHSTR)), group[i] = TAKEN;
    }
    for (uint8_t g = USER; g < GROUPS; g++) FOR_LOOP(i, count)
        if (group[i] == g) memcpy(maps[n++], old[i], sizeof(PATHSTR));
    free(old), free(group);
}
