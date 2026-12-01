#ifndef cl_session_h
#define cl_session_h

#include "common/common.h"

/* Getting a player into a game before the menus: the first-run setup and LAN map transfer. */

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

#endif
