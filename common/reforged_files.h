/* reforged_files.h - the art of the player's own Warcraft III: Reforged install, behind the setting fs_reforged. */
#ifndef REFORGED_FILES_H
#define REFORGED_FILES_H

#include "shared.h"
#include <strings.h>

/* A name that starts so asks for Reforged's file, and only the renderer writes one. A classic name always gives the
 * classic file, so the game's rules, a save and another player's machine never depend on the setting. */
#define BZ_REFORGED_PREFIX "_hd\\"

#ifdef __APPLE__
#define BZ_REFORGED_DIR "/Applications/Warcraft III"
#elif defined(_WIN32)
#define BZ_REFORGED_DIR "C:\\Program Files (x86)\\Warcraft III"
#else
#define BZ_REFORGED_DIR "" /* no usual place: the player names it */
#endif

/* The setting is on and the install opens. */
bool Reforged_Active(void);
/* A model of this name may have a stand-in: any but the interface's. Inline, for the renderer is a library of its own. */
static inline bool Reforged_HasStandIn(cstring_t name) { return strncasecmp(name, "UI\\", 3) && strncasecmp(name, "UI/", 3); }
/* The file of a prefixed name as an open file, or NULL. Any thread; the caller closes it as any archive member. */
handle_t Reforged_OpenFile(cstring_t name);
/* Its effect would be missing, so the classic model stays; for tests. */
bool Reforged_LosesEffect(cstring_t name, uint8_t const *model, uint32_t size);
/* What a model with nothing but particles and a clear stand-in is known by; for tests. */
bool Reforged_IsClearPicture(uint8_t const *dds, uint32_t size);
bool Reforged_EffectPicture(uint8_t const *model, uint32_t size, string_t out, uint32_t out_size);
/* The classic name of a prefixed texture that Reforged lacks. False when `name` has no prefix. */
bool Reforged_ClassicName(cstring_t name, string_t out, uint32_t out_size);

#endif
