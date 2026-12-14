#ifdef BZ_TESTS
/*
 * t_texttag_audience.c — a text tag reaches only the clients whose player it shows for (#2202, #2138,
 * docs/architecture/fog-leaks.md). Every tag was multicast with a visible-players mask that only the client applied
 * when drawing, so a tag a map showed one player under GetLocalPlayer, and every Gold Mine Workers count with its
 * mine's entity and position, reached every machine.
 */
#include "t_utils.h"

#define TTA_TEXT "secret 7" // the tag's text; what a client that may not see it must never receive

static struct {
    char text[64];    /* the last string written */
    bool remove;      /* the last message was a removal */
    uint32_t fields;  /* fields written since the last send */
    int32_t ints[8];  /* the first integers written */
    uint32_t got[2];  /* per player: messages carrying TTA_TEXT */
    uint32_t gone[2]; /* per player: removals */
    uint32_t multicast_text; /* multicasts carrying TTA_TEXT */
} tta;

static void tta_write(pfWriteType_t type, void const *value) {
    if (tta.fields < 8 && (type == PF_BYTE || type == PF_SHORT || type == PF_LONG))
        tta.ints[tta.fields] = *(int32_t const *)value;
    if (type == PF_STRING) strlcpy(tta.text, value, sizeof(tta.text));
    tta.fields++;
}
static void tta_reset_message(void) { tta.fields = 0, tta.text[0] = '\0'; }
static void tta_unicast(edict_t *ent) {
    uint32_t const player = ent && ent->client ? ent->client->ps.number : 99;
    if (player < 2 && !strcmp(tta.text, TTA_TEXT)) tta.got[player]++;
    if (player < 2 && tta.fields == 5 && tta.ints[4] == 0) tta.gone[player]++;
    tta_reset_message();
}
static void tta_multicast(vec3_t const *origin, multicast_t to) {
    (void)origin, (void)to;
    if (!strcmp(tta.text, TTA_TEXT)) tta.multicast_text++;
    tta_reset_message();
}
static int tta_font(cstring_t name, uint32_t size) { (void)name, (void)size; return 3; }

TEST(wc3_texttag_audience, a_tag_for_one_player_reaches_only_that_player) {
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    __typeof__(gi.multicast) multicast = gi.multicast;
    __typeof__(game_test_media.FontIndex) font = game_test_media.FontIndex;
    uint32_t const max_clients = game.max_clients;
    texttag_t tag = { .has_text = true, .has_position = true, .x = 1500.0f, .y = -700.0f, .height = 0.024f,
                      .lifespan = 5.0f, .fadepoint = 4.0f, .color = COLOR32_WHITE, .permanent = true };
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(&tta, 0, sizeof(tta));
    strlcpy(tag.text, TTA_TEXT, sizeof(tag.text));
    game.max_clients = MAX(max_clients, 2u);
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, game.clients[i].connected = true, g_edicts[i].client = &game.clients[i];
    gi.Write = tta_write, gi.unicast = tta_unicast, gi.multicast = tta_multicast, game_test_media.FontIndex = tta_font;

    G_SendTextTag(&tag, 4, 1u << 0, false); /* SetTextTagVisibility(tag, true) for Player 0 alone */
    T_EQ(tta.got[0], 1);
    T_EQ(tta.got[1], 0);           /* it had the text, the spot and the mine's entity */
    T_EQ(tta.multicast_text, 0);
    T_EQ(tta.gone[1], 1);          /* a tag it may have had before goes */
    G_SendTextTag(&tag, 4, (1u << 0) | (1u << 1), false); /* shown to everyone: one message for all */
    T_EQ(tta.multicast_text, 1);
    T_EQ(tta.got[1], 0);

    gi.Write = write, gi.unicast = unicast, gi.multicast = multicast, game_test_media.FontIndex = font;
    FOR_LOOP(i, 2) game.clients[i].connected = false;
    game.max_clients = max_clients;
}

#endif
