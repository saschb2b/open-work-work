#ifndef BZ_ONLINE_H
#define BZ_ONLINE_H

/* A guest's installed copy of an Internet lobby's map (common/online_map.c), decided by Online_Join before it joins:
 * the same CRC plays; a missing (or unreadable) map downloads from the host after joining, as on LAN; a different
 * copy, or a path the map transfer would not store (FS_UserMapPathValid), is refused. The game list shows it for
 * every listed game (onlineGame_t.map, menuGameMap_t). */
typedef enum { ONLINE_MAP_SAME, ONLINE_MAP_MISSING, ONLINE_MAP_DIFFERENT, ONLINE_MAP_UNSAFE } onlineMap_t;
bool Online_MapCrc(cstring_t path, uint32_t *crc);
onlineMap_t Online_CheckMap(cstring_t path, uint32_t host_crc);
onlineMap_t Online_MapVerdict(cstring_t path, bool read, uint32_t crc, uint32_t host_crc);

/* One advertised Internet game, read from its lobby's attributes (online_attributes) by the adapter and copied to
 * the menu's menuLanGame_t by client/cl_main.c. hostname is the game's name, which the host's server sets to the
 * map's title (svs.lobby.map_name). */
typedef struct {
    char address[64], hostname[80], mapname[80];
    char host[32];        /* the host player's name; "" for a host that predates the attribute */
    uint32_t players, maxPlayers, speed, slots, crc;
    uint32_t created;     /* Unix seconds the host's lobby was created; 0 for a host that predates the attribute */
    onlineMap_t map;      /* the viewer's copy of the map, filled by the adapter, never published */
} onlineGame_t;

/* One public lobby attribute: the key, where it lands in onlineGame_t and whether a lobby without it is ignored.
 * Hosts publish every row and searches read every row (common/online_eos.c); a row added later is optional, so
 * older and newer copies of the same protocol still list each other's games. */
typedef struct {
    cstring_t key;
    bzFieldType_t type;   /* BZ_FIELD_CHAR_ARRAY (a string) or BZ_FIELD_U32 (an EOS int64 within uint32_t) */
    uint32_t offset, size;
    bool required;
} onlineAttribute_t;

extern onlineAttribute_t const online_attributes[];

bool Online_SetAttribute(onlineGame_t *game, onlineAttribute_t const *attribute, cstring_t text, int64_t value);

#ifdef BZ_EOS
#ifdef BZ_TESTS
void Online_Acceptance_f(void);
#endif
void Online_Fixture_f(void); /* tests/online_fixture.inc: canned rooms for the Internet list, with OWW_UI_TEST=1 */
bool Online_Begin(void);
void Online_Frame(uint32_t msec);
void Online_Shutdown(void);
cstring_t Online_Status(void);
bool Online_Ready(void);
bool Online_IsHost(void);
bool Online_HostReady(void);
bool Online_InLobby(void);
bool Online_ConnectionLost(NETSOURCE source, netadr_t const *address);
/* A new search. full: rooms without a free slot too (they cannot be joined); rescan: read the listed maps on disk
 * again instead of the CRCs remembered since Online_Begin. */
void Online_Refresh(bool full, bool rescan);
uint32_t Online_NumGames(void);
bool Online_Game(uint32_t index, onlineGame_t *out);
void Online_Join(uint32_t index);
bool Online_TakeConnection(netadr_t *address);
void Online_Leave(void);
void Online_Host(cstring_t map, cstring_t name, uint32_t players, uint32_t slots, uint32_t speed);
void Online_CloseAdmission(void);
/* Internet rejoin (docs/architecture/internet-rejoin.md). A host holds (or releases) a player of the
 * running game, whom its P2P transport then admits even after it left the room, as a crashed game does. A guest
 * rejoins a host by its Product User ID alone: the room is private once the game started. */
void Online_HoldPeer(netadr_t const *address, bool hold);
bool Online_Rejoin(netadr_t const *host);
/* A guest outside any room opens a P2P path to a kept game's host for out-of-band queries ("info"), which the host
 * answers only while it holds this player (#1236). Joining, hosting, rejoining or leaving ends it. */
bool Online_Probe(netadr_t const *host);
void Online_Send(NETSOURCE source, int length, void const *data, netadr_t const *to);
int Online_Receive(NETSOURCE source, netadr_t *from, sizeBuf_t *message);
#else
static inline bool Online_Begin(void) { return false; }
static inline void Online_Frame(uint32_t msec) { (void)msec; }
static inline void Online_Shutdown(void) {}
static inline cstring_t Online_Status(void) { return "Internet play requires an EOS-enabled build."; }
static inline bool Online_Ready(void) { return false; }
static inline bool Online_IsHost(void) { return false; }
static inline bool Online_HostReady(void) { return false; }
static inline bool Online_InLobby(void) { return false; }
static inline bool Online_ConnectionLost(NETSOURCE source, netadr_t const *address) { (void)source; (void)address; return false; }
static inline void Online_Refresh(bool full, bool rescan) { (void)full; (void)rescan; }
static inline uint32_t Online_NumGames(void) { return 0; }
static inline bool Online_Game(uint32_t index, onlineGame_t *out) { (void)index; (void)out; return false; }
static inline void Online_Join(uint32_t index) { (void)index; }
static inline bool Online_TakeConnection(netadr_t *address) { (void)address; return false; }
static inline void Online_Leave(void) {}
static inline void Online_Host(cstring_t map, cstring_t name, uint32_t players, uint32_t slots, uint32_t speed) {
    (void)map; (void)name; (void)players; (void)slots; (void)speed;
}
static inline void Online_CloseAdmission(void) {}
static inline void Online_HoldPeer(netadr_t const *address, bool hold) { (void)address; (void)hold; }
static inline bool Online_Rejoin(netadr_t const *host) {
    (void)host; fprintf(stderr, "Online_Rejoin: this build has no EOS transport\n"); return false;
}
static inline bool Online_Probe(netadr_t const *host) { (void)host; return false; } /* no Internet list to fill */
static inline void Online_Send(NETSOURCE source, int length, void const *data, netadr_t const *to) {
    (void)source; (void)length; (void)data; (void)to;
    fprintf(stderr, "Online_Send: this build has no EOS transport\n");
}
static inline int Online_Receive(NETSOURCE source, netadr_t *from, sizeBuf_t *message) {
    (void)source; (void)from; (void)message; return 0;
}
#endif
#endif
