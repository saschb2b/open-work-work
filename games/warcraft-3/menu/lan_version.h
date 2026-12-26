/*
 * lan_version.h — what the LAN list says of a game whose host's program is of another version (issue #3457,
 * docs/architecture/lan-versions.md): the end of its row, and why Join cannot take it. client/cl_main.c compares the
 * network protocols (menuGameNet_t), screens/lan_join.c shows both texts.
 */
#ifndef LAN_VERSION_H
#define LAN_VERSION_H

#include "menu_local.h"

void LanVersion_Tag(menuLanGame_t const *game, string_t out, size_t size);
bool LanVersion_Reason(menuLanGame_t const *game, string_t out, size_t size);

#endif
