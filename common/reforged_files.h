/* reforged_files.h - the art of the player's own Warcraft III: Reforged install, behind the setting fs_reforged. */
#ifndef REFORGED_FILES_H
#define REFORGED_FILES_H

#include "shared.h"
#include <strings.h>

/* A name that starts so asks for Reforged's file. On a classic map a classic name always gives the classic file, so the
 * game's rules, a save and another player's machine never depend on the setting. Only a map of Reforged's own campaign,
 * written for its tables and scripts, reads those (Reforged_SetMap). */
#define BZ_REFORGED_PREFIX "_hd\\"

/* A name that starts so asks for the classic file whatever the settings say, and one with Reforged's prefix for
 * Reforged's, so that the two can be shown beside each other. For the renderer alone. */
#define BZ_CLASSIC_PREFIX "_sd\\"

#ifdef __APPLE__
#define BZ_REFORGED_DIR "/Applications/Warcraft III"
#elif defined(_WIN32)
#define BZ_REFORGED_DIR "C:\\Program Files (x86)\\Warcraft III"
#else
#define BZ_REFORGED_DIR "" /* no usual place: the player names it */
#endif

/* What a player may leave classic, each by a setting of its own beside fs_reforged (r_reforged_units and so on). */
typedef enum {
    REFORGED_ENVIRONMENT, /* ground, cliffs, water, trees and doodads */
    REFORGED_UNITS,
    REFORGED_HEROES,
    REFORGED_BUILDINGS,
    REFORGED_ICONS,       /* and the HUD around them */
    REFORGED_EFFECTS,     /* spells, missiles and items */
    REFORGED_GROUPS
} reforgedGroup_t;
#define REFORGED_ANY (1u << REFORGED_GROUPS) /* in r_reforged_groups: the install is in use, whatever the groups say */

/* The setting was on when it was last taken over, and the install opens. */
bool Reforged_Active(void);
/* Takes the settings over: at the start, in the main menu, and before `map` ("" for none) loads. fs_reforged stays on
 * between two missions of Reforged's. What is drawn follows with the session (R_TakeArtSetting). */
void Reforged_Apply(cstring_t map);
/* A model of this name may have a stand-in: any but the interface's. Inline, for the renderer is a library of its own. */
static inline bool Reforged_HasStandIn(cstring_t name) { return strncasecmp(name, "UI\\", 3) && strncasecmp(name, "UI/", 3); }
/* The file of a prefixed name as an open file, or NULL. Any thread; the caller closes it as any archive member. */
handle_t Reforged_OpenFile(cstring_t name);
/* Before a map loads, by its name: while one of Reforged's campaign ("Campaign\\...") runs, Reforged_OpenData gives
 * Reforged's tables and scripts for the classic names, and the map's own files are found as "Campaign\\...w3x\\file",
 * as the renderer asks for its minimap. */
void Reforged_SetMap(cstring_t name);
/* After the map's own files and before the classic archives: a map of that campaign, or a table or script while one
 * runs. */
handle_t Reforged_OpenData(cstring_t name);
/* After everything else: a model or picture the classic data lacks, while a map of Reforged's runs. */
handle_t Reforged_OpenMissing(cstring_t name);
/* Its effect would be missing, so the classic model stays; for tests. */
bool Reforged_LosesEffect(cstring_t name, uint8_t const *model, uint32_t size);
/* Writes the movie that stands for "Movies\\HumanOp.mpq" to `video` and its soundtrack, a file of its own, to `sound`. */
bool Reforged_ExtractMovie(cstring_t name, cstring_t video, cstring_t sound);
/* What a model with nothing but particles and a clear stand-in is known by; for tests. */
bool Reforged_IsClearPicture(uint8_t const *dds, uint32_t size);
bool Reforged_EffectPicture(uint8_t const *model, uint32_t size, string_t out, uint32_t out_size);
/* The classic name of a prefixed texture that Reforged lacks. False when `name` has no prefix. */
bool Reforged_ClassicName(cstring_t name, string_t out, uint32_t out_size);

#endif
