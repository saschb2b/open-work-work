#ifndef REFORGED_STRINGS_H
#define REFORGED_STRINGS_H

#include "common/shared.h"

/* The text Reforged's GlobalStrings.fdf has for a key such as LEADERBOARD_HU02_FARMS that the classic one lacks. False
 * without Reforged's files, and for a source that is a text and not a key. */
bool G_ReforgedString(cstring_t key, string_t out, uint32_t out_size);
/* The same in a given StringList. */
bool G_FindListedString(cstring_t list, cstring_t key, string_t out, uint32_t out_size);

#endif
