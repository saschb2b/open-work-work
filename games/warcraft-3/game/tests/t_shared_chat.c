#ifdef BZ_TESTS
/*
 * t_shared_chat.c — a chat line typed on the guest's machine of a shared co-op seat names the guest (issue #1322,
 * docs/games/warcraft-3/coop-campaign.md). Both machines play the host's one campaign player, and a line was sent
 * from that player, so the guest's line read the host's name. The server names the machine acting
 * (game_export.ClientView) and the person at it (game_import.ViewName); the line keeps the player's colour.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);

static char tshc_host[] = "Host";

/* The server's answer: the guest connected as "Guest" on view 1; view 0 is the host's machine. */
static cstring_t tshc_view_name(edict_t *ent, int32_t view) { (void)ent; return view == 1 ? "Guest" : view == 0 ? "HostPC" : NULL; }

static cstring_t tshc_last(gameClient_t const *client) {
    messageLine_t const *line = &client->message.lines[0];
    return line->inuse ? line->text : "";
}

static void tshc_say(edict_t *clent, uint32_t view, cstring_t text) {
    globals.ClientView(clent, view, CLIENT_VIEW_ENTER);
    G_ClientCommand(clent, 2, (cstring_t[]){ "say", text });
    globals.ClientView(clent, view, CLIENT_VIEW_EXIT);
}

TEST(wc3_shared_chat, a_line_typed_by_the_guest_names_the_guest) {
    __typeof__(gi.ViewName) old = gi.ViewName;
    edict_t *clent = &g_edicts[0];
    gameClient_t *client;

    setup_test_world();
    G_ResetClientViews();
    client = clent->client;
    client->connected = true, client->ps.number = 0, client->ps.color = 0, client->ps.name = tshc_host;
    memset(&client->message, 0, sizeof(client->message));
    gi.ViewName = tshc_view_name;
    tshc_say(clent, 1, "follow me");
    T_ASSERT(strstr(tshc_last(client), "|cffff0303Guest|r: follow me") != NULL);
    /* the host's own machine still speaks as the player, whose name a script may have set */
    tshc_say(clent, 0, "on my way");
    T_ASSERT(strstr(tshc_last(client), "|cffff0303Host|r: on my way") != NULL);
    gi.ViewName = old;
    G_ResetClientViews();
}
#endif
