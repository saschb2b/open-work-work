/* What changes in a running game who is shown what: each change made by what makes it there, a script's native, a client
 * that leaves or a builder at work, and read from what the machines are sent after the game's own frames (G_RunFrame). */
#include "units/build_preview.h"

static void apl_frames(uint32_t count) { FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame(); }

/* A running game of apl_players' three, each pointing at the world, whose script does `change` after one second and `back`
 * after two. */
static void apl_game(cstring_t change, cstring_t back) {
    char source[1024];
    apl_world();
    snprintf(source, sizeof(source),
             "function change takes nothing returns nothing\n%s\nendfunction\n"
             "function back takes nothing returns nothing\n%s\nendfunction\n"
             "function main takes nothing returns nothing\n"
             "    call TimerStart(CreateTimer(), 1.0, false, function change)\n"
             "    call TimerStart(CreateTimer(), 2.0, false, function back)\n"
             "endfunction\n", change, back);
    T_ASSERT(run_test_jass(source));
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 3) apl_point(i, (int16_t)(100 * i), 50);
}

/* A script may end the alliance on either side, the shared sight or the player's part in the game at any time, and give
 * it back: the ally is gone with the next frame. Its client is not asked meanwhile, so once it is an ally again it is
 * shown from its next report on. (Alliance 5 is shared vision and state 11 the observer; the fixture names neither.) */
TEST(wc3_ally_plans, what_a_script_does_to_an_ally_counts_at_once) {
    static struct { cstring_t call, gone, back; } const changes[] = {
        { "SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, ", "false", "true" },
        { "SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, ", "false", "true" },
        { "SetPlayerAlliance(Player(2), Player(0), ConvertAllianceType(5), ", "false", "true" },
        { "SetPlayerState(Player(2), ConvertPlayerState(11), ", "1", "0" },
        { "RemovePlayer(Player(2), ", "PLAYER_GAME_RESULT_DEFEAT", NULL }, /* for good */
    };
    FOR_LOOP(i, sizeof(changes) / sizeof(*changes)) {
        bool const back = changes[i].back != NULL;
        char gone[128], again[128] = "";
        snprintf(gone, sizeof(gone), "call %s%s)", changes[i].call, changes[i].gone);
        if (back) snprintf(again, sizeof(again), "call %s%s)", changes[i].call, changes[i].back);
        apl_game(gone, again);
        apl_frames(5);
        T_EQ(apl_seen(0).count.pointers, 1);
        apl_frames(7);
        T_ASSERT(!apl_seen(0).shown); T_ASSERT(!apl_asked(2));
        apl_frames(10);
        T_EQ(apl_asked(2), back);
        apl_point(2, 700, 50), apl_frames(1);
        T_EQ(apl_seen(0).count.pointers, back);
    }
}

/* An enemy a script makes an ally shows its plans from then on, without either player touching an option. */
TEST(wc3_ally_plans, an_ally_a_script_makes_is_shown) {
    apl_game("call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)\n"
             "call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)\n"
             "call SetPlayerAlliance(Player(1), Player(0), ConvertAllianceType(5), true)", "");
    apl_frames(5);
    T_ASSERT(!apl_asked(1)); T_EQ(apl_seen(0).count.pointers, 1);
    apl_frames(7);
    T_ASSERT(apl_asked(1));
    apl_point(1, 700, 50), apl_frames(1);
    T_EQ(apl_seen(0).count.pointers, 2);
    T_EQ(apl_seen(0).pointers[0].id, 1); T_EQ(apl_seen(0).pointers[0].x, 700);
}

/* A cinematic hides the interface of whoever it is shown to (ShowInterface) and so the others' plans; when it ends they
 * are shown again. Who plays on goes on seeing them. */
TEST(wc3_ally_plans, a_maps_cinematic_hides_the_plans) {
    apl_game("if GetLocalPlayer() == Player(0) then\ncall ShowInterface(false, 0.0)\nendif", "call ShowInterface(true, 0.0)");
    apl_frames(12);
    T_ASSERT(!apl_seen(0).shown); T_EQ(apl_seen(2).count.pointers, 1);
    apl_frames(10), apl_point(2, 700, 50), apl_frames(1);
    T_EQ(apl_seen(0).count.pointers, 1); T_EQ(apl_seen(0).pointers[0].x, 700);
}

/* A script that takes the control from the players (EnableUserControl) stops their orders and their cameras, not their
 * pointers: they go on showing each other what they look at. */
TEST(wc3_ally_plans, a_pointer_moves_on_without_user_control) {
    apl_game("call EnableUserControl(false)", "");
    apl_frames(12);
    T_ASSERT(game.clients[2].no_control);
    apl_point(2, 500, -600), apl_frames(1);
    T_EQ(apl_seen(0).pointers[0].x, 500); T_EQ(apl_seen(0).pointers[0].y, -600);
}

/* A player who leaves is gone with the next frame. One who comes back tells its choices again before begin, and is shown
 * from its first report on, not where it pointed before it left. */
TEST(wc3_ally_plans, a_player_who_leaves_is_gone_until_it_points_again) {
    edict_t *left = g_edicts + 2;
    apl_game("", "");
    apl_frames(5);
    T_EQ(apl_seen(0).count.pointers, 1);
    globals.ClientDisconnect(left), apl_frames(1);
    T_ASSERT(!apl_seen(0).shown);
    apl_choose(2, "cl_share_plans", true), globals.ClientBegin(left), apl_frames(1);
    T_ASSERT(left->client->connected && apl_asked(2) && !apl_seen(0).shown);
    apl_point(2, -300, 50), apl_frames(1);
    T_EQ(apl_seen(0).pointers[0].x, -300);
}

static cstring_t apl_guest; /* the person at player 0's second machine */
static cstring_t apl_guest_name(edict_t *ent, int32_t view) { (void)ent; return view == 1 ? apl_guest : NULL; }

/* What the second machine of player 0 does: it tells whether it shares its plans, and points. */
static void apl_guest_does(bool share, int16_t x) {
    globals.ClientView(g_edicts, 1, CLIENT_VIEW_ENTER);
    if (share) apl_choose(0, "cl_share_plans", true);
    apl_point(0, x, 50);
    globals.ClientView(g_edicts, 1, CLIENT_VIEW_EXIT);
    apl_run(1);
}

/* A co-op machine that leaves takes its plan along. Whoever comes to its slot next has not said yet that it shares, and
 * goes by its own name once it is seen. */
TEST(wc3_ally_plans, a_guest_that_leaves_takes_its_plan_along) {
    __typeof__(gi.ViewName) const old = gi.ViewName;
    aplSeen_t seen;
    apl_world(), gi.ViewName = apl_guest_name;
    apl_guest = "Dan", apl_guest_does(true, 500);
    seen = apl_seen(2);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.pointers[0].x, 500); T_ASSERT(apl_named(seen.pointers, "Dan"));
    globals.ClientView(g_edicts, 1, CLIENT_VIEW_GONE), apl_run(1);
    T_ASSERT(!apl_seen(2).shown);

    apl_guest = "Eve", apl_guest_does(false, 600);
    T_ASSERT(!apl_seen(2).shown);
    apl_guest_does(true, 600), apl_guest_does(false, 700);
    seen = apl_seen(2);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.pointers[0].x, 700); T_ASSERT(apl_named(seen.pointers, "Eve"));
    globals.ClientView(g_edicts, 1, CLIENT_VIEW_GONE);
    gi.ViewName = old;
}

/* An ordered site is shown while its builder walks there. The frame in which it starts takes the site away, and the
 * structure everybody sees stands there instead: never both, and never neither. */
TEST(wc3_ally_plans, an_ordered_site_is_shown_until_its_builder_starts_it) {
    edict_t *worker, *structure = NULL;
    uint32_t walked = 0;

    apl_game("", "");
    worker = apl_builder();
    worker->movetype = MOVETYPE_STEP, worker->think = monster_think, worker->collision = 16;
    gi.LinkEntity(worker);
    G_ClientCommand(g_edicts + 2, 3, (cstring_t[]){ "point", "64", "64" });
    apl_frames(1);
    T_EQ(apl_seen(0).count.ghosts, 1); T_EQ(apl_seen(0).ghosts[0].x, 64);
    for (; walked < 100 && !structure; walked++) {
        apl_point(2, 300, 50), apl_frames(1);
        FILTER_EDICTS(ent, ent->inuse && ent->class_id == APL_BARRACKS && !G_IsBuildPreview(ent)) structure = ent;
        T_EQ(apl_seen(0).count.ghosts, !structure);
    }
    T_ASSERT(structure && walked > 5);
    if (structure) { T_FEQ(structure->s.origin2.x, 64, 0.001f); T_FEQ(structure->s.origin2.y, 64, 0.001f); }
}
