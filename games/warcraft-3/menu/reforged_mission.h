#ifndef REFORGED_MISSION_H
#define REFORGED_MISSION_H

#include "common/shared.h"

/* The map a campaign mission plays: `map_path`, or with fs_reforged on the same mission of Reforged's own campaign when
 * the install has it. `out` holds the answer and may not be `map_path`. */
void UI_MissionMap(cstring_t map_path, string_t out, uint32_t out_size);

#endif
