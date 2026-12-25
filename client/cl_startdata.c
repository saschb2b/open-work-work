/*
 * cl_startdata.c - what a game sends before its map can load: the configstrings and the baselines of the map's entities
 * (docs/architecture/start-data.md). On the host's own machine they come in the pages of the signon. Another machine
 * fetches them as one packed block (cl_mapxfer.c), which holds the same messages.
 */

#include "client.h"

/* The block from its offer (svc_start_data) until it is read. */
static struct {
    bool due;     /* offered, not here yet */
    bool reading; /* its messages are being read */
    bool newer[MAX_CONFIGSTRINGS]; /* configstrings that changed since the offer */
} cl_start;

/* The host offers a block (due), or the connection that waited for one is gone. */
void CL_StartDataExpect(bool due) {
    memset(&cl_start, 0, sizeof(cl_start));
    cl_start.due = due;
}

/* One configstring, of the start data or changed in the running game. */
void CL_ParseConfigString(sizeBuf_t *msg) {
    static PATHSTR last_world;
    PATHSTR value = "", olds = "";
    int const sent = MSG_ReadShort(msg), index = sent & (CS_LATER - 1);
    bool const later = sent & CS_LATER;
    if (index >= MAX_CONFIGSTRINGS) {
        Com_Error(ERR_DROP, "configstring %d > MAX_CONFIGSTRINGS", sent);
    }
    if (index == CS_STATUSBAR) {
        if (!MSG_Read(msg, value, sizeof(value))) {
            Com_Error(ERR_DROP, "Truncated binary configstring %d", index);
        }
    } else
        MSG_ReadString(msg, value);
    /* A change comes on the reliable stream while the block is on its way, which holds the string as it was before. */
    if (cl_start.reading && cl_start.newer[index]) return;
    cl_start.newer[index] = cl_start.due;
    if (index != CS_STATUSBAR) snprintf(olds, sizeof(olds), "%s", cl.configstrings[index]);
    memcpy(cl.configstrings[index], value, sizeof(value));
    if (index >= CS_GENERAL && index < CS_GENERAL + CS_MAX_NAMES / ENT_NAMES_PER_CS)
        entity_name_pool_decode(cl.configstrings[index]);
    /* A replay's seek reads the signon again: what was shown before stays loaded. */
    cl.later[index] = later, cl.named[index] = later && (!*olds || cl.named[index]);
    if (cl.refresh_prepped && !cl.named[index])
        CL_UpdateConfigString(index, olds);
    if (index == CS_WORLD && cl.configstrings[index][0] &&
        strcmp(last_world, cl.configstrings[index])) {
        strlcpy(last_world, cl.configstrings[index], sizeof(last_world));
        CL_BeginLoadingMap(cl.configstrings[index]);
    }
}

/* The block is here and whole: read its messages as if the host had just sent them, then let the map load. */
void CL_ReadStartData(uint8_t *bytes, uint32_t size) {
    sizeBuf_t msg = { .data = bytes, .maxsize = size, .cursize = size };
    cl_start.due = false, cl_start.reading = true;
    CL_ParseServerMessage(&msg);
    CL_StartDataExpect(false);
    cl.precache_ready = true;
}
