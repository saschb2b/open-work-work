#ifndef cl_session_h
#define cl_session_h

#include "common/common.h"

/* Getting a player into a game before the menus: the launcher, LAN map transfer and LAN rejoin. */

/* The renderer and its window, with the display flags given (videoFlag_t); it does nothing the second time. CL_Init
 * brings it up with the game's display, the launcher and the editor with VID_WINDOWED, whatever the game's is. */
void CL_InitRenderer(uint32_t flags);
void CL_InitRendererSized(uint32_t width, uint32_t height, uint32_t flags);
/* Usable display bounds for display 0 (initialising SDL video if needed), so the launcher opens at its final size. */
bool CL_QueryDisplayBounds(size2_t *out);
/* Desktop UI scale factor (1..4): reads Xft.dpi / 96 on X11/XWayland, 1 where the OS scales windows itself. */
float CL_DisplayScale(void);

/* What comes from the host in pieces, joiner side (cl_mapxfer.c; docs/architecture/network.md): the lobby map, a save or
 * the replay, and the game's start data. */
void CL_MapTransferLobby(cstring_t map_path);
void CL_MapTransferFrame(void);
bool CL_MapTransferPacket(netadr_t const *from, sizeBuf_t *msg);
void CL_ParseHostNews(uint32_t op, sizeBuf_t *msg);
void CL_ParseSaveOffer(sizeBuf_t *msg, bool fetch);
void CL_ParseStartData(sizeBuf_t *msg, bool fetch);
void CL_CopyTransferRefuse(void);
bool CL_ReceivedReplay(void);
void CL_MapTransferReset(void);
void CL_MapTransferSession(void);

/* Configstrings and the block of start data they come in (cl_startdata.c). */
void CL_StartDataExpect(bool due);
void CL_ReadStartData(uint8_t *bytes, uint32_t size);
void CL_ParseConfigString(sizeBuf_t *msg);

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
bool CL_RejoinOnline(clRejoin_t *out);
void CL_RejoinFailed(void);
void CL_ParseRejoin(sizeBuf_t *msg);
void CL_RejoinSelect(clRejoin_t const *entry);
bool CL_RejoinCurrent(clRejoin_t *out);
void CL_RejoinOffer(void);
void CL_RejoinUserinfo(cstring_t name, string_t out, uint32_t size);
void CL_RejoinSignon(void);
void CL_RejoinMapReady(void);

/* A LAN game that goes on when its host leaves or is lost, the guest's side (cl_handover.c;
 * docs/architecture/host-migration.md). */
void CL_ParseHostTransfer(sizeBuf_t *msg, bool live);
bool CL_HandoverWants(void);
bool CL_HandoverCopy(uint8_t *bytes, uint32_t size, uint32_t raw);
void CL_HandoverCall(netadr_t const *from, uint32_t player, cstring_t text);
bool CL_HandoverMoved(void);
bool CL_HandoverLost(bool silent);
void CL_HandoverFrame(void);
void CL_HandoverArrived(void);
void CL_HandoverReset(void);

/* What it asks of the session (cl_main.c). */
void CL_DisconnectInternal(cstring_t reason, bool notify, bool queue_menu);
bool CL_ConnectRejoin(cstring_t host, unsigned short port, clRejoin_t const *rejoin);
void CL_PrepareSessionMap(cstring_t map);

#endif
