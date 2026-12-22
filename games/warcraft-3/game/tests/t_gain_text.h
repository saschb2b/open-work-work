#ifndef T_GAIN_TEXT_H
#define T_GAIN_TEXT_H
#ifdef BZ_TESTS
#include "t_utils.h"

/* Every "+N" that player 0 was sent between gtx_begin and gtx_end, one after the other, as in "+89+6". */
static char gtx_seen[64];
static struct {
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int (*font)(cstring_t, uint32_t);
} gtx_saved;

static void gtx_write(pfWriteType_t type, void const *value) {
    if (type == PF_STRING && value && *(cstring_t)value == '+') strlcat(gtx_seen, value, sizeof(gtx_seen));
}
static void gtx_unicast(edict_t *viewer) { (void)viewer; }
static int gtx_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

static void gtx_begin(void) {
    gtx_seen[0] = '\0';
    gtx_saved.write = gi.Write; gtx_saved.unicast = gi.unicast; gtx_saved.font = game_test_media.FontIndex;
    gi.Write = gtx_write; gi.unicast = gtx_unicast; game_test_media.FontIndex = gtx_font;
    game.clients[0].connected = true;
}

static cstring_t gtx_end(void) {
    gi.Write = gtx_saved.write; gi.unicast = gtx_saved.unicast; game_test_media.FontIndex = gtx_saved.font;
    game.clients[0].connected = false;
    return gtx_seen;
}
#endif
#endif
