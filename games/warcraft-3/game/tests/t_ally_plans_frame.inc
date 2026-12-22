/* Whose plans a machine is sent, and what one frame has room for. */
#include <unistd.h> /* dup and dup2, to read what a frame logs */

static void apl_button(uint32_t player, cstring_t command) {
    G_ClientCommand(g_edicts + player, 2, (cstring_t[]){ "button", command });
}

/* What allies prepare costs nothing in a game where nobody looks: no client is asked for its pointer and no frame
 * carries the section, whatever pointers, orders, sites and selections there are. */
TEST(wc3_ally_plans, nobody_watching_asks_for_nothing_and_sends_nothing) {
    apl_world();
    FOR_LOOP(i, 3) apl_see(i, false);
    G_IssueUnitBuildOrder(apl_builder(), APL_BARRACKS, &(vec2_t){ 64, 64 }, false, 2);
    G_SelectEntity(game.clients, apl_unit(0, 0, 0));
    apl_button(0, "CmdAttack");
    FOR_LOOP(i, 3) apl_point(i, 100, 100);
    FOR_LOOP(tick, 3) {
        apl_run(1);
        FOR_LOOP(i, 3) T_ASSERT(!apl_asked(i) && !apl_seen(i).shown);
    }
}

/* A computer's client sends no userinfo and has no pointer. What a script selects for it and where its workers are to
 * build is no plan, and its slot, which holds nothing, is not taken for the first player's. */
TEST(wc3_ally_plans, a_computer_ally_is_shown_to_nobody) {
    edict_t *worker;
    apl_world();
    G_ResetClientViews(), apl_see(0, true), apl_see(1, true);
    ((mapInfo_t *)level.mapinfo)->players[2].playerType = kPlayerTypeComputer, game.clients[2].connected = false;
    worker = apl_builder();
    T_ASSERT(G_IssueUnitBuildOrder(worker, APL_BARRACKS, &(vec2_t){ 64, 64 }, false, 2));
    T_ASSERT(worker->selected & 1u << 2);
    apl_run(2);
    T_ASSERT(!apl_seen(0).shown);
    FOR_LOOP(i, 3) T_ASSERT(!apl_asked(i));
}

/* Asked for a player number nobody has, the client lookup answers with its last client (G_GetPlayerClientByNumber):
 * whoever that is, is not shown in the place of the one who is gone. */
TEST(wc3_ally_plans, nobody_is_shown_in_a_missing_players_place) {
    gameClient_t *last = game.clients + MAX_PLAYERS - 1;
    bool const connected = last->connected;
    apl_world();
    last->connected = true;
    apl_point(2, 100, 100), apl_run(1);
    T_ASSERT(apl_seen(0).shown);
    game.clients[2].ps.number = MAX_PLAYERS;
    apl_run(1);
    game.clients[2].ps.number = 2, last->connected = connected;
    T_ASSERT(!apl_seen(0).shown);
}

/* While nobody watches, a client tells nothing, so its last place grows old: who watches again sees the pointer from its
 * next report on, not where it was minutes ago. */
TEST(wc3_ally_plans, a_pointer_nobody_watched_is_not_shown_where_it_was) {
    apl_world();
    apl_point(2, 100, 100), apl_run(1);
    T_ASSERT(apl_seen(0).shown);
    apl_see(0, false), apl_run(1);
    apl_see(0, true), apl_run(1);
    T_ASSERT(apl_asked(2) && !apl_seen(0).shown);
    apl_point(2, 300, 100), apl_run(1);
    T_EQ(apl_seen(0).pointers[0].x, 300);
}

/* The four boxes are the plans' own; the client's other preferences are not, and G_UserinfoCommand has to hear so to log
 * one that nobody reads. */
TEST(wc3_ally_plans, another_preference_is_no_plans_option) {
    apl_world();
    T_ASSERT(G_SetPlanOption(g_edicts, "cl_ally_orders", true));
    T_ASSERT(!G_SetPlanOption(g_edicts, "cl_ally_plans", true));
}

/* Whom somebody watched on the last map says nothing about the machines of this one: nobody is asked before the first
 * tick has found who watches. */
TEST(wc3_ally_plans, a_new_map_asks_nobody_for_a_pointer_yet) {
    apl_world(), apl_run(1);
    T_ASSERT(apl_asked(2));
    G_ResetClientViews(), apl_choose(2, "cl_share_plans", true); /* as its client says before begin */
    T_ASSERT(!apl_asked(2));
}

/* A pause has no frame that writes the cursors, so the change of who is watched writes them, for each machine of a
 * player: a partner left out would point unseen until the game goes on. */
TEST(wc3_ally_plans, a_pause_asks_both_machines_of_a_player) {
    edict_t *clent = g_edicts + 2;
    bool guest;
    apl_world(), apl_see(0, false), apl_see(2, false);
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    apl_choose(2, "cl_share_plans", true);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    apl_run(1);
    T_ASSERT(!apl_asked(2));
    apl_see(0, true), globals.PausedFrame(FRAMETIME);
    T_ASSERT(apl_asked(2));
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    guest = apl_asked(2);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    globals.ClientView(clent, 1, CLIENT_VIEW_GONE);
    T_ASSERT(guest);
}

/* Both machines of a player have its ordered sites as entities already (SVF_OWNER_ONLY); only the allies get them as
 * ghosts. */
TEST(wc3_ally_plans, a_players_own_sites_are_not_shown_to_its_machines) {
    edict_t *clent = g_edicts + 2;
    apl_world();
    G_IssueUnitBuildOrder(apl_builder(), APL_BARRACKS, &(vec2_t){ 64, 64 }, false, 2);
    apl_button(2, "CmdCancel");
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    apl_see(2, true), apl_choose(2, "cl_share_plans", true), apl_point(2, 500, 500);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    apl_run(1);
    T_EQ(apl_seen(0).count.ghosts, 1);
    T_EQ(apl_seen(2).count.pointers, 1); T_EQ(apl_seen(2).count.ghosts, 0);
    globals.ClientView(clent, 1, CLIENT_VIEW_GONE);
}

/* Sites are not all that only its owner is sent. The flag an ally's selected Barracks sends its units to waits for no
 * builder: it is no plan, and stays the ally's own. */
TEST(wc3_ally_plans, an_allys_rally_flag_is_no_site) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    edict_t *barracks, *flag;
    apl_world();
    barracks = apl_unit(2, 0, 0), barracks->data.UnitProfile = &profile;
    G_SelectEntity(game.clients + 2, barracks);
    T_ASSERT(G_SetRallyPoint(barracks, &(vec2_t){ 256, 256 }));
    flag = game.clients[2].rally_indicator;
    T_ASSERT(flag && flag->svflags & SVF_OWNER_ONLY && flag->s.player == 2);
    apl_run(1);
    T_EQ(apl_seen(0).count.marks, 1); T_EQ(apl_seen(0).count.ghosts, 0);
}

/* Who has the world in ally colours sees the plans in them too: pointer, structures and selections alike. */
TEST(wc3_ally_plans, plans_follow_the_viewers_ally_color_mode) {
    stbIniCache_t const misc = game.config.misc;
    aplSeen_t seen;
    apl_world();
    game.config.misc = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, "[TeamColorFilter]\nColorIndexAlly=11\n"));
    G_IssueUnitBuildOrder(apl_builder(), APL_BARRACKS, &(vec2_t){ 64, 64 }, false, 2);
    apl_point(2, 100, 100), apl_run(1);
    FOR_LOOP(i, 2) {
        uint32_t const color = i ? 11 : 2;
        game.clients[0].ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = i ? WC3_MINIMAP_ALLY_COLOR_WORLD : WC3_MINIMAP_ALLY_COLOR_PLAYERS;
        seen = apl_seen(0);
        T_EQ(seen.count.pointers, 1); T_EQ(seen.count.ghosts, 2); T_EQ(seen.count.marks, 1);
        T_EQ(seen.pointers[0].color, color); T_EQ(seen.marks[0].color, color);
        T_EQ(seen.ghosts[0].color, color); T_EQ(seen.ghosts[1].color, color);
    }
    game.clients[0].ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = 0;
    Stb_IniCacheFree(&game.config.misc), game.config.misc = misc;
}

/* A frame carries as many structures and selections as its reader takes (MAX_PEER_GHOSTS, MAX_PEER_MARKS), and not one
 * more, which the client would refuse with everything else in the frame. A script may select more than a player can. */
TEST(wc3_ally_plans, a_frame_carries_no_more_than_its_reader_takes) {
    edict_t *worker;
    aplSeen_t seen;
    apl_world();
    level.alliances[0][1] = level.alliances[1][0] = level.alliances[0][2];
    worker = apl_builder(), G_DeselectEntity(game.clients + 2, worker), apl_button(2, "CmdCancel");
    FOR_LOOP(i, MAX_PEER_GHOSTS) T_NOT_NULL(G_CreateBuildPreview(worker, APL_BARRACKS, &(vec2_t){ i * 32.0f, 512 }));
    FOR_LOOP(i, MAX_PEER_MARKS / 2) apl_unit(2, i * 8.0f, 0)->selected = 1u << 1 | 1u << 2;
    apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.ghosts, MAX_PEER_GHOSTS); T_EQ(seen.count.marks, MAX_PEER_MARKS);
    G_CreateBuildPreview(worker, APL_BARRACKS, &(vec2_t){ 0, 1024 });
    apl_unit(2, 0, 64)->selected = 1u << 2;
    apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.ghosts, MAX_PEER_GHOSTS); T_EQ(seen.count.marks, MAX_PEER_MARKS);
}

/* A queue longer than that is shown from its beginning, which is built first, and behind the structure in its player's
 * hand, which moves while the others stand. */
TEST(wc3_ally_plans, a_long_queue_leaves_out_its_end) {
    vec2_t hand = { 100, 100 };
    edict_t *worker;
    aplSeen_t seen;
    apl_world();
    worker = apl_builder();
    FOR_LOOP(i, MAX_PEER_GHOSTS + 2) T_NOT_NULL(G_CreateBuildPreview(worker, APL_BARRACKS, &(vec2_t){ i * 64.0f, 512 }));
    apl_point(2, hand.x, hand.y), apl_run(1);
    G_SnapBuildingPoint(APL_BARRACKS, &hand);
    seen = apl_seen(0);
    T_EQ(seen.count.ghosts, MAX_PEER_GHOSTS);
    T_EQ(seen.ghosts[0].x, (int16_t)hand.x); T_EQ(seen.ghosts[0].y, (int16_t)hand.y);
    FOR_LOOP(i, MAX_PEER_GHOSTS - 1) T_EQ(seen.ghosts[i + 1].x, (int16_t)(i * 64));
}

/* Once the selections are gone the structures go too, from the last one ordered to the one in hand, and the pointer with
 * its name stays. */
TEST(wc3_ally_plans, a_tight_frame_keeps_the_pointer_over_the_structures) {
    static uint8_t data[1024];
    uint32_t const pointer = sizeof(peersHeader_t) + sizeof(peerPointer_t), ghost = sizeof(peerGhost_t);
    peerGhost_t first;
    peersHeader_t count;
    edict_t *worker;

    apl_world();
    worker = apl_builder();
    FOR_LOOP(i, 2) G_CreateBuildPreview(worker, APL_BARRACKS, &(vec2_t){ 512, i * 512.0f });
    apl_point(2, 100, 100), apl_run(1);
    T_EQ(G_WriteAllyPlans(g_edicts, data, sizeof(data)), pointer + 3 * ghost + sizeof(peerMark_t));
    T_EQ(G_WriteAllyPlans(g_edicts, data, pointer + 2 * ghost - 1), pointer + ghost);
    memcpy(&count, data, sizeof(count)), memcpy(&first, data + pointer, sizeof(first));
    T_EQ(count.pointers, 1); T_EQ(count.ghosts, 1); T_EQ(count.marks, 0);
    T_ASSERT(first.x < 256); /* the one in hand, not the ordered ones */
    T_EQ(G_WriteAllyPlans(g_edicts, data, pointer + ghost - 1), pointer);
}

/* A terrain mask that waits for its next rows keeps the room for one of them however much the allies select: without it
 * the blight of a busy game would never arrive. */
TEST(wc3_ally_plans, selections_leave_the_terrain_mask_its_room) {
    static uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    uint32_t const at = 2 * sizeof(uint16_t); /* the flags and the tints, of which there are none */
    uint32_t size = at + sizeof(peersHeader_t) + sizeof(peerPointer_t) + 4 * sizeof(peerMark_t);
    peersHeader_t count;
    uint16_t header;

    apl_world();
    FOR_LOOP(i, 12) G_SelectEntity(game.clients + 2, apl_unit(2, 64.0f * i, 0));
    apl_point(2, 10, 10), apl_run(1);
    G_BlightMarkClientFull(g_edicts);
    size += sizeof(terrainMaskChunk_t) + 1 + (level.blight.width + 7) / 8; /* one row: how it is packed, and its cells */
    T_ASSERT(G_WriteClientDatagram(g_edicts, data, size) <= size);
    memcpy(&header, data, sizeof(header)), memcpy(&count, data + at, sizeof(count));
    T_EQ(header, BZ_GAME_DATAGRAM_PEERS | BZ_GAME_DATAGRAM_ENTITY_TINTS | BZ_GAME_DATAGRAM_TERRAIN_MASK);
    T_EQ(count.pointers, 1); T_EQ(count.marks, 4);
}

/* Colours that do not fit are left out as a whole, their count included, so the plans follow the frame's flags at once:
 * where the count would have been the client looks for the first pointer. */
TEST(wc3_ally_plans, plans_take_the_place_of_colours_left_out) {
    uint8_t data[200] = { 0 }; /* 40 colours are 240 bytes */
    uint16_t header;
    peersHeader_t count;
    peerPointer_t pointer;

    apl_world();
    FOR_LOOP(i, 40) {
        edict_t *unit = apl_unit(0, 32.0f * i, 0);
        G_SetUnitFlag(unit, UNIT_FLAG_VERTEX_COLOR_SET, true);
        unit->vertex_color = MAKE(color32_t, 0, 0, 200, 255);
    }
    apl_point(2, 10, 20), apl_run(1);
    T_EQ(G_WriteClientDatagram(g_edicts, data, sizeof(data)), sizeof(header) + sizeof(count) + sizeof(pointer));
    memcpy(&header, data, sizeof(header)), memcpy(&count, data + sizeof(header), sizeof(count));
    memcpy(&pointer, data + sizeof(header) + sizeof(count), sizeof(pointer));
    T_EQ(header, BZ_GAME_DATAGRAM_PEERS);
    T_EQ(count.pointers, 1); T_EQ(pointer.x, 10); T_EQ(pointer.y, 20);
}

/* The weather goes first, and a frame too small for all of it is not sent. What is left for the plans is less than
 * nothing there, which is no room without an end. */
TEST(wc3_ally_plans, a_frame_too_small_for_its_weather_is_not_written_past) {
    uint8_t data[128];
    uint32_t const size = sizeof(uint16_t) + sizeof(wc3WeatherEffect_t) - 1;

    apl_world();
    T_NOT_NULL(G_WeatherAdd(&(box2_t){ { 0, 0 }, { 512, 512 } }, MAKEFOURCC('R','A','h','r'), true));
    apl_point(2, 10, 10), apl_run(1);
    memset(data, 0xa5, sizeof(data));
    T_EQ(G_WriteClientDatagram(g_edicts, data, size), 0u);
    for (uint32_t i = size; i < sizeof(data); i++) T_EQ(data[i], 0xa5);
    G_WeatherRemove(level.weather_effects);
}

/* The lines logged while player 0's machine is written `frames` frames with room for `size` bytes each. */
static uint32_t apl_logged(uint32_t frames, uint32_t size) {
    static uint8_t data[1024];
    FILE *log = tmpfile();
    int const old = dup(STDERR_FILENO);
    uint32_t lines = 0;
    bool caught;

    fflush(stderr);
    caught = log && old >= 0 && dup2(fileno(log), STDERR_FILENO) != -1;
    FOR_LOOP(i, frames) G_WriteAllyPlans(g_edicts, data, size);
    fflush(stderr);
    if (old >= 0) caught &= dup2(old, STDERR_FILENO) != -1, close(old);
    T_ASSERT(caught); /* now that a failure is seen again */
    if (!log) return 0;
    rewind(log);
    for (int c; (c = fgetc(log)) != EOF;) lines += c == '\n';
    fclose(log);
    return lines;
}

/* A frame that has to leave something out says so in the log, but only the first: ten a second would drown the rest. */
TEST(wc3_ally_plans, what_is_left_out_is_logged_once) {
    uint32_t const room = sizeof(peersHeader_t) + sizeof(peerPointer_t); /* the selection finds none */
    apl_world();
    G_SelectEntity(game.clients + 2, apl_unit(2, 0, 0));
    apl_point(2, 10, 10), apl_run(1);
    T_ASSERT(apl_logged(1, room) <= 1); /* none when a test before this one left something out already */
    T_EQ(apl_logged(10, room), 0u);
}
