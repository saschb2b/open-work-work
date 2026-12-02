/*
 * menu.h — menu library public interface.
 *
 * Defines the import/export function tables for the menu library following
 * the same pattern as the renderer (client/tr_public.h) and game DLL
 * (server/game.h).
 *
 * The client fills menuImport_t with callbacks for file I/O, memory allocation,
 * and command execution, then calls M_GetAPI() to receive the menuExport_t *function table.
 *
 * The menu library loads FDF files, builds frame hierarchies, manages menu
 * navigation, and handles input events. It owns its string table (loaded from
 * war3skins.txt) for localization. Commands are executed via Cmd_ExecuteText;
 * the engine's command dispatcher handles routing (local vs server).
 */
#ifndef menu_h
#define menu_h

#include "client/tr_public.h"


#ifndef MENU_MOUSE_EVENT_DEFINED
#define MENU_MOUSE_EVENT_DEFINED
typedef enum {
    MENU_MOUSE_MOVE,
    MENU_MOUSE_DOWN,
    MENU_MOUSE_UP,
    MENU_MOUSE_SCROLL,
} menuMouseEvent_t;
#endif

/* Pack/unpack signed 16-bit dx/dy into the generic int32_t param (WinAPI MAKELPARAM style). */
#define MENU_MOUSE_PARAM(dx, dy)  ((int32_t)(((uint16_t)(int16_t)(dx)) | ((uint32_t)((uint16_t)(int16_t)(dy)) << 16)))
#define MENU_MOUSE_PARAM_X(p)     ((int16_t)(((uint32_t)(p)) & 0xFFFF))
#define MENU_MOUSE_PARAM_Y(p)     ((int16_t)((((uint32_t)(p)) >> 16) & 0xFFFF))

typedef struct {
    char address[64];
    char hostname[80];
    char mapname[80];
    uint32_t players;
    uint32_t maxPlayers;
    uint32_t speed;
    uint32_t slots;
    char game[17];              /* a running game's id (LAN "game" key); empty for a lobby */
    bool rejoin;                /* running, and this player holds a token for it (client/cl_rejoin.c) */
} menuLanGame_t;

/* The game's own updates as the main menu shows them (client/cl_update.c, docs/updates.md). */
typedef enum {
    MENU_UPDATE_NONE,        /* no newer release known, or updates are off */
    MENU_UPDATE_AVAILABLE,   /* a newer release: offer it */
    MENU_UPDATE_DOWNLOADING, /* fetching and unpacking it; percent */
    MENU_UPDATE_READY,       /* unpacked: it goes in at the next start */
    MENU_UPDATE_FAILED,      /* the download, or this start's install, failed; error says why */
} menuUpdateState_t;

typedef struct {
    menuUpdateState_t state;
    uint32_t serial;      /* changes with each new state: the menu shows each state's box once */
    uint32_t percent;     /* of the download */
    bool can_install;     /* this copy can replace its own files; why_not says why not */
    bool can_retry;       /* a failed update can be tried again (the release is known) */
    bool lan_differs;     /* the release's network protocol is not this build's: no LAN games between them */
    char version[32];     /* the release's X.Y.Z */
    char current[32];     /* this build's version */
    char error[160];
    char why_not[96];
} menuUpdate_t;

/* One map of the map browser's list (client/cl_mapsite.c, docs/map-browser.md): the site's row, its own page once
 * fetched (detailed), and whether this exact file is on disk. */
typedef struct {
    uint32_t id;          /* the site's map id */
    uint32_t players, downloads;
    uint32_t width, height; /* playable area in cells; 0 until detailed */
    char tileset;         /* war3map.w3i's tileset letter; 0 until detailed */
    bool detailed;        /* the map's own page was read: version, tileset, description */
    bool newer;           /* the site has a newer version of this map */
    bool on_disk;         /* this map and version is on disk at path */
    bool too_big;         /* the site states more than any map (BZ_MAPXFER_MAX_SIZE): garbage, not downloaded */
    char name[128], author[64], file[128], size[24], category[48], date[24];
    char version[32], suggested[48];
    char desc[512];
    char path[MAX_PATHLEN]; /* "Maps\epicwar\<folder>\<file>" or wherever the same file already was */
    char preview[MAX_PATHLEN]; /* the site's preview picture once decoded: cache\mapsite\<id>.tga */
} menuMapSiteRow_t;

/* The map browser's state. Actions are console commands (mapsite_search, mapsite_more, mapsite_select,
 * mapsite_get), so scripts drive it as the screen does. */
typedef struct {
    uint32_t serial;      /* changes whenever a row or the state changes: the screen rebuilds then */
    uint32_t count;       /* rows loaded */
    uint32_t page, pages; /* pages loaded, and how many the site has for the search */
    bool available;       /* this system can reach the site (libcurl on Linux) */
    bool busy;            /* a search page is on its way */
    uint32_t getting;     /* the id being downloaded, 0 for none */
    uint32_t percent;     /* of that download */
    uint32_t stored;      /* the id last stored or found on disk: the screen offers to use it */
    char query[64];
    char status[160];     /* what happened last, for the info line */
} menuMapSite_t;

/* Callbacks provided by the client to the menu library.
 * The UI imports file I/O, memory allocation, and command forwarding. */
typedef struct {
    /* File system operations (archive-agnostic, Quake 3 pattern) */
    int (*FS_ReadFile)(cstring_t fileName, void **buf);  /* Returns file size, allocates buf */
    void (*FS_FreeFile)(void *buf);
    bool (*FS_IsArchiveMounted)(cstring_t archiveName);
    int (*FS_GetFileList)(cstring_t path, cstring_t extension, char *listbuf, int bufsize);
    void (*FS_RegisterArchiveMapSource)(cstring_t archive, cstring_t manifest,
                                        cstring_t virtual_prefix, cstring_t archive_prefix);
    void (*FS_WriteFile)(cstring_t path, void const *data, int size); /* Write to local disk */
    void (*UserPath)(cstring_t rel, string_t out, uint32_t out_size); /* Resolve writable per-user game data */
    /* Manual save slots belong to the engine; the menu never traverses the host filesystem or parses save headers. */
    uint32_t (*ListSaves)(string_t out, uint32_t out_size); /* NUL-delimited basenames, newest first */
    bool (*GetSaveMap)(cstring_t name, string_t map, uint32_t map_size); /* Reject unreadable/mismatched headers */
    bool (*DeleteSave)(cstring_t name);
    void (*LoadSavedGame)(cstring_t name); /* Queue the client session-boundary load */
    
    /* Memory allocation */
    handle_t (*MemAlloc)(long size);
    void (*MemFree)(handle_t);
    
    /* Asset indexing (for textures, models, fonts) */
    int (*ImageIndex)(cstring_t imageName);
    int (*ModelIndex)(cstring_t modelName);     /* register model by name, return cl.models index */
    int (*FontIndex)(cstring_t fontName, uint32_t fontSize);
    
    /* Command execution (following Quake 3 pattern)
     * UI executes console commands; engine dispatcher handles routing */
    void (*Cmd_AddCommand)(cstring_t name, void (*function)(void));
    int (*Cmd_Argc)(void);
    cstring_t (*Cmd_Argv)(int arg);
    cstring_t (*Cmd_ArgsFrom)(int arg);
    void (*Cmd_ExecuteText)(cstring_t text);
    void (*ServerCommand)(cstring_t text);
    cstring_t (*Cvar_String)(cstring_t name, cstring_t fallback);
    void (*Cvar_Set)(cstring_t name, cstring_t value);
    void (*Cvar_Register)(cstring_t name, cstring_t default_value, uint32_t flags); /* Declare a menu-owned preference without replacing an existing value */
    cstring_t (*GetConfigString)(uint32_t index);
    void (*LAN_RefreshServers)(void);
    uint32_t (*LAN_NumServers)(void);
    bool (*LAN_Server)(uint32_t index, menuLanGame_t *out);
    void (*LAN_ConnectServer)(uint32_t index);
   
    /* Internet room service; the game menu chooses the flow. */
    bool (*Online_Begin)(void);
    cstring_t (*Online_Status)(void);
    bool (*Online_Ready)(void);
    bool (*Online_HostReady)(void);
    void (*Online_Refresh)(void);
    uint32_t (*Online_NumGames)(void);
    bool (*Online_Game)(uint32_t index, menuLanGame_t *out);
    void (*Online_Join)(uint32_t index);
    void (*Online_Leave)(void);

    /* Renderer access for frame drawing */
    refExport_t * (*GetRenderer)(void);
    
    /* Output */
    void (*Printf)(cstring_t fmt, ...);

    /* Sound */
    void (*PlaySound)(uint32_t kit_id);
    void (*PlaySoundByName)(cstring_t name);
    void (*PlayMusic)(cstring_t playlist);
    void (*StopMusic)(void);

    /* Full-screen pre-rendered movie playback. Returns false when unsupported or unavailable. */
    bool (*PlayMovie)(cstring_t path);
    void (*SavePath)(cstring_t rel, string_t out, uint32_t out_size); /* Resolve a game-owned save below the user save directory. */
    void (*UpdateStatus)(menuUpdate_t *out); /* The game's own updates, for the main menu's box. */
    void (*MapSiteStatus)(menuMapSite_t *out);                 /* The map browser (docs/map-browser.md). */
    bool (*MapSiteRow)(uint32_t index, menuMapSiteRow_t *out); /* One of its rows; false past the end. */
} menuImport_t;

/* Function table exported by the menu library to the client. */
typedef struct {
    /* Initialization and shutdown */
    void (*Init)(void);
    void (*Shutdown)(void);
    
    /* Main loop integration — called at draw time with current client time */
    void (*Refresh)(uint32_t time);
    
    /* Input event handling */
    void (*KeyEvent)(int key, uint32_t mods, bool down, uint32_t time);
    void (*TextInput)(cstring_t text);
    bool (*MouseEvent)(menuMouseEvent_t event, int x, int y, int32_t param, uint32_t mods);
    /* Move a pointer to the nearest menu control in the requested direction. */
    bool (*GamepadNavigate)(int direction, int x, int y, int *out_x, int *out_y);
    
    void (*UpdateLobbySetup)(lobbyState_t const *state);
    /* One received lobby chat line, passed as data (never through the command buffer). Optional. */
    void (*LobbyChat)(cstring_t text, bool own);
} menuExport_t;

/* Entry point called by the client to get the UI function table.
 * The client must fill the menuImport_t struct before calling this. */
menuExport_t M_GetAPI(menuImport_t mi);

#endif
