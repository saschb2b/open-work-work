#ifndef cl_session_h
#define cl_session_h

#include "common/common.h"

/* Getting a player into a game before the menus: the launcher, LAN map transfer and LAN rejoin. */

/* The renderer and its window; CL_Init calls it, and it does nothing the second time. The launcher and the editor
 * bring it up in a plain window instead (CL_InitRendererWindowed, cl_launcher.c), whatever the game's display
 * settings say. */
void CL_InitRenderer(void);
void CL_InitRendererWindowed(void);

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
