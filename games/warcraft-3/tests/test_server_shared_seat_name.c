/* test_server_shared_seat_name.c — the game asks who sits at one machine of a shared seat (game_import.ViewName,
 * issue #1322): a co-op guest's chat line names the guest, not the host's player it plays. The answer is the name each
 * connection gave, found by the connection's view of the seat. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

TEST(server_shared_seat_name, each_view_answers_its_connections_name) {
    static edict_t seat[2];

    memset(&svs, 0, sizeof(svs));
    svs.num_clients = 3;
    FOR_LOOP(i, 3) svs.clients[i].state = cs_spawned, svs.clients[i].edict = &seat[i == 2], svs.clients[i].view = i & 1;
    snprintf(svs.clients[0].name, sizeof(svs.clients[0].name), "Host");
    snprintf(svs.clients[1].name, sizeof(svs.clients[1].name), "Guest");
    snprintf(svs.clients[2].name, sizeof(svs.clients[2].name), "Other");
    T_STREQ(PF_ViewName(&seat[0], 0), "Host");
    T_STREQ(PF_ViewName(&seat[0], 1), "Guest");
    T_ASSERT(PF_ViewName(&seat[0], 2) == NULL); /* no machine plays that view */
    T_ASSERT(PF_ViewName(&seat[1], 1) == NULL); /* another player's machine is no view of this seat */
    svs.clients[1].state = cs_connected; /* a guest still loading plays no view yet */
    T_ASSERT(PF_ViewName(&seat[0], 1) == NULL);
}
