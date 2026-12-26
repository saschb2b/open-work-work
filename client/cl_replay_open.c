/*
 * cl_replay_open.c — a replay opened by name or by its file: the `replay` command of the menu's list, of the console and
 * of the command line, where a double click on a replay puts its path, and a file dropped on the window
 * (docs/architecture/replays.md#opening-a-file).
 *
 * One that cannot be watched is answered in the menu. Before, a damaged file or one of another version said so in the
 * console alone, and one whose map is not on this computer stood at its loading picture for two minutes.
 */
#include "client.h"
#include "cl_process.h"
#include "cl_replay.h"
#include "common/server_api.h"

/* Why the replay at path cannot be watched, a word menu_replay_failed knows; NULL when it can, as far as its header
 * tells. Another format version leaves the rest of the header unread (Replay_ReadHeader), so it is asked first. */
static cstring_t CL_ReplayProblem(cstring_t path, replayHeader_t *hdr) {
    bool const read = Replay_ReadHeader(path, hdr);
    if (hdr->version && hdr->version != BZ_REPLAY_VERSION) return hdr->version < BZ_REPLAY_VERSION ? "older" : "newer";
    if (!read || !hdr->num_perspectives) return "file";
    if (hdr->protocol != BZ_PROTOCOL_VERSION) return hdr->protocol < BZ_PROTOCOL_VERSION ? "older" : "newer";
    return FS_FileExists(hdr->map) ? NULL : "map";
}

/* `replay [file]`: a name in <home>/replays (its folders too) or a path; LastReplay.owr without one. The menu is told
 * the reason as a word and reads the map's name from a cvar: the name comes from the file, which anybody can have
 * made, so it never becomes part of a command. */
void CL_ReplayOpen(cstring_t name) {
    replayHeader_t hdr = { 0 };
    PATHSTR path;
    cstring_t why = "file";
    char command[32];
    if (!name || !*name) name = BZ_REPLAY_LAST;
    if (cls.state != ca_disconnected || SV_IsActive()) {
        CL_ReplayStart(name); /* says why not */
        return;
    }
    if (CL_ReplayPath(name, path, sizeof(path))) why = CL_ReplayProblem(path, &hdr);
    if (!why && !CL_ReplayStart(name)) why = "file"; /* damaged behind its header */
    if (!why) return;
    CON_printf("Cannot play the replay %s (%s).", name, why);
    Cvar_Set("cl_replay_map", hdr.map);
    snprintf(command, sizeof(command), "menu_replay_failed %s\n", why);
    Cbuf_AddText(command);
}

/* A replay dropped on the window. On macOS it is also how a double click reaches a program that runs. The menu plays
 * it. A game or another replay goes on, and the file opens in a window of its own, as a double click does elsewhere. */
void CL_ReplayDropped(cstring_t path) {
    cstring_t const args[] = { "-play", "-data", Cvar_String("data", ""), Cvar_Integer("fs_expansion", 0) ? "-tft" : "-roc", path };
    if (cls.state == ca_disconnected && !SV_IsActive()) Cbuf_AddCommand("replay", path);
    else if (!CL_StartSelf(args, sizeof(args) / sizeof(*args))) CON_printf("Leave the game before watching a replay.");
}
