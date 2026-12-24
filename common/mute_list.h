#ifndef MUTE_LIST_H
#define MUTE_LIST_H

/* The names a player has muted for good (#2970, docs/games/warcraft-3/chat.md#mute), as the cvar cl_muted_players keeps
 * them: the one muted first in front, a backslash between two. No player's name holds a backslash, since the server
 * makes a blank of it (SV_LobbySanitizeText). The client adds and removes names and tells the game who of them plays
 * (client/cl_mute.c), the main menu reads the command in a lobby's chat box (menu/screens/game_setup.c) and lists the
 * names in Options (menu/screens/options_controls.c), and the game writes the answer into its chat
 * (player/chat_squelch.c). */

#include <stdio.h>
#include "shared.h"

#define BZ_MUTE_LIST "cl_muted_players" // the cvar; its value fits a PATHSTR, as what Options keeps for Cancel has to
#define BZ_MUTE_GAP "\\" // between two names
#define BZ_MUTE_NAMES 32 // names; as many as a pop-up of the main menu holds (UI_MAX_MENU_ITEMS)

/* What follows "/mute" or "/unmute" at the head of a chat line; NULL when the line is neither. Capital letters count:
 * "/Mute Foe", as a phone writes it, would go out as a line for Foe to read. */
static inline cstring_t MuteList_Command(cstring_t line, bool *on) {
    size_t const n = strcspn(line, " \t");
    *on = n == strlen("/mute") && !strncasecmp(line, "/mute", n);
    return *on || (n == strlen("/unmute") && !strncasecmp(line, "/unmute", n)) ? line + n : NULL;
}

/* What became of a mute command, for the one who typed it. */
typedef enum {
    BZ_MUTE_ON,     /* the name is on the list */
    BZ_MUTE_OFF,    /* it no longer is */
    BZ_MUTE_NOBODY, /* nobody here has the name, and it is not on the list */
} muteAnswer_t;

/* The next name of the list, or its end. */
static inline cstring_t MuteList_Next(cstring_t at) {
    at += strcspn(at, BZ_MUTE_GAP);
    return at + (*at != '\0');
}

/* Where the name stands in the list, compared whole and without case; NULL when it is not there. */
static inline string_t MuteList_Find(PATHSTR list, cstring_t name) {
    size_t const length = strlen(name);
    for (cstring_t at = list; *at; at = MuteList_Next(at))
        if (length && strcspn(at, BZ_MUTE_GAP) == length && !strncasecmp(at, name, length)) return list + (at - list);
    return NULL;
}

/* Takes the name at `at` out, with the gap behind it or, of the last one, the gap before it. */
static inline void MuteList_Cut(PATHSTR list, string_t at) {
    cstring_t const next = MuteList_Next(at);
    if (*next) memmove(at, next, strlen(next) + 1);
    else at[at > list ? -1 : 0] = '\0';
}

/* Puts a name that is not there at the end. A full list loses the names muted first, so a new one always finds room;
 * each is named in the log. */
static inline void MuteList_Add(PATHSTR list, cstring_t name) {
    size_t const length = strlen(name);
    uint32_t count = 0;
    if (!length || length >= sizeof(PATHSTR) || MuteList_Find(list, name)) return;
    for (cstring_t at = list; *at; at = MuteList_Next(at)) count++;
    for (; *list && (count >= BZ_MUTE_NAMES || strlen(list) + 1 + length >= sizeof(PATHSTR)); count--) {
        fprintf(stderr, "mute: the list is full, %.*s is no longer on it\n", (int)strcspn(list, BZ_MUTE_GAP), list);
        MuteList_Cut(list, list);
    }
    if (*list) strcat(list, BZ_MUTE_GAP);
    strcat(list, name);
}

/* The answer in words. A mute goes by the name alone, so it says so, and how to end it. */
static inline void MuteList_Answer(string_t line, size_t size, muteAnswer_t answer, cstring_t name) {
    if (!*name) snprintf(line, size, "Type /mute or /unmute and a player's name.");
    else if (answer == BZ_MUTE_ON) snprintf(line, size, "Anyone called %s is muted until you type /unmute %s.", name, name);
    else if (answer == BZ_MUTE_OFF) snprintf(line, size, "%s is no longer muted.", name);
    else snprintf(line, size, "Nobody called %s is here or muted.", name);
}

#endif
