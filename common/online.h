#ifndef BZ_ONLINE_H
#define BZ_ONLINE_H

/* Whether this player's copy of a listed game's map is the host's: same path and CRC. Mirrors menuGameMap_t
 * (client/menu.h), which the browser reads. */
typedef enum {
    ONLINE_MAP_UNKNOWN,   /* not checked (LAN rows; an Internet row before its search finished) */
    ONLINE_MAP_MISSING,   /* no file at the host's path */
    ONLINE_MAP_DIFFERENT, /* a file there, with another CRC: joining is refused */
    ONLINE_MAP_SAME,
} onlineMap_t;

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
static inline void Online_Send(NETSOURCE source, int length, void const *data, netadr_t const *to) {
    (void)source; (void)length; (void)data; (void)to;
    fprintf(stderr, "Online_Send: this build has no EOS transport\n");
}
static inline int Online_Receive(NETSOURCE source, netadr_t *from, sizeBuf_t *message) {
    (void)source; (void)from; (void)message; return 0;
}
#endif
#endif
