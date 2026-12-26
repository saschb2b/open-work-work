/*
 * lan_version.c — games of another version of the program in the LAN list (lan_version.h).
 */
#include "lan_version.h"

/* What the row of such a game ends with. A host from before the "version" key says nothing of itself, but every one of
 * those speaks an older protocol, so its row can say that much. Empty for a game this program can join. */
void LanVersion_Tag(menuLanGame_t const *game, string_t out, size_t size) {
    if (game->net == MENU_GAME_NET_SAME) out[0] = '\0';
    else if (game->version[0]) snprintf(out, size, " (version %s)", game->version);
    else snprintf(out, size, " (older version)");
}

/* Why Join cannot take this game and who has to update, in the shape of retail's NETERROR texts: what is wrong, an
 * empty line, what to do. False for a game this program can join. */
bool LanVersion_Reason(menuLanGame_t const *game, string_t out, size_t size) {
    char host[64] = "an older version of Open Work Work";
    if (game->net == MENU_GAME_NET_SAME) return false;
    if (game->version[0]) snprintf(host, sizeof(host), "Open Work Work %s", game->version);
    snprintf(out, size, "This game runs on %s and you have %s.|n|n%s", host, mi.version, game->net == MENU_GAME_NET_NEWER ?
             "Update your game before you join." : "The host has to update before you can join.");
    return true;
}
