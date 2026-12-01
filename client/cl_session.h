#ifndef cl_session_h
#define cl_session_h

#include "common/common.h"

/* Getting a player into a game before the menus: the first-run setup, LAN map transfer and LAN rejoin. */

/* First-run setup (cl_setup.c): find or choose the Warcraft III folder before any data is mounted. The renderer it
 * brings up is the one the game keeps; CL_Init calls CL_InitRenderer, which does nothing the second time. */
void CL_InitRenderer(void);
bool CL_FirstRunSetup(string_t out, size_t out_size, bool *tft, cstring_t problem);

/* LAN map transfer, joiner side (cl_mapxfer.c; docs/architecture/network.md). */
void CL_MapTransferLobby(cstring_t map_path);
void CL_MapTransferFrame(void);
bool CL_MapTransferPacket(netadr_t const *from, sizeBuf_t *msg);
void CL_MapTransferReset(void);

/* Loading screen (cl_view.c): the status text shows its alternate string (the frame's tooltip) while this client
 * waits, either for a key press (cl_loading_wait) or, in a multiplayer game, for the others to finish loading. */
bool CL_LoadingShowsAlternateText(uint32_t now);

/* LAN rejoin, client side (cl_rejoin.c; docs/architecture/network.md, "LAN rejoin"). One rejoin.txt entry: the
 * running game's id and this player's token (16 lowercase hex digits each), the host, the name it joined with and
 * the map. */
typedef struct {
    char game[17], token[17], host[64];
    UINAME name;
    PATHSTR map;
} clRejoin_t;
bool CL_RejoinParseLine(cstring_t line, clRejoin_t *out);
bool CL_RejoinFind(cstring_t game, clRejoin_t *out);
void CL_RejoinStore(clRejoin_t const *entry);
void CL_ParseRejoin(sizeBuf_t *msg);
void CL_RejoinSelect(clRejoin_t const *entry);
void CL_RejoinUserinfo(cstring_t name, string_t out, uint32_t size);
void CL_RejoinSignon(void);
void CL_RejoinMapReady(void);

#endif
