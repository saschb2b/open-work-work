/* A host's room after Start (common/online_game.c, issue #1260): the service lists it again only while the running
 * game takes a late observer, with its game id, and keeps it private otherwise; without the EOS SDK. */
#include "common/common.h"
#include "common/online.h"
#include "shared/test.h"

static onlineAttribute_t const *online_watch_row(cstring_t key) {
    for (onlineAttribute_t const *row = online_attributes; row->key; row++)
        if (!strcmp(row->key, key)) return row;
    return NULL;
}

TEST(online_game, a_started_room_is_listed_only_while_its_game_takes_an_observer) {
    onlineGame_t hosted = { .maxPlayers = 2, .slots = 2 };
    onlineAdmission_t admission = Online_Admission(&hosted, false);
    T_ASSERT(admission.advertised); T_EQ(admission.members, 2u); /* the lobby: its slots */
    admission = Online_Admission(&hosted, true);
    T_ASSERT(!admission.advertised); T_EQ(admission.members, ONLINE_MAX_MEMBERS); /* started: private */
    hosted.observe = 1; /* without the game's id a watcher could not name it: still private */
    T_ASSERT(!Online_Admission(&hosted, true).advertised);
    snprintf(hosted.game, sizeof(hosted.game), "%s", "0000000000000e0b");
    admission = Online_Admission(&hosted, true);
    T_ASSERT(admission.advertised); T_EQ(admission.members, ONLINE_MAX_MEMBERS); /* room for every watcher */
}

/* The two rows are optional (older copies of one protocol still list each other) and a search reads them into the
 * row's game; an id longer than a game id is refused, never cut. */
TEST(online_game, a_listed_running_game_carries_its_id_and_observe) {
    onlineGame_t game = { 0 };
    onlineAttribute_t const *id = online_watch_row("game"), *observe = online_watch_row("observe");
    T_NOT_NULL(id); T_NOT_NULL(observe);
    if (!id || !observe) return;
    T_ASSERT(!id->required && !observe->required);
    T_ASSERT(Online_SetAttribute(&game, id, "0000000000000e0b", 0));
    T_ASSERT(Online_SetAttribute(&game, observe, NULL, 1));
    T_STREQ(game.game, "0000000000000e0b"); T_EQ(game.observe, 1u);
    T_ASSERT(!Online_SetAttribute(&game, id, "0000000000000e0b0", 0));
}
