/* cl_replay_drop_test.inc - a replay dropped on the window plays there and is no map to import (issue #3428); included
 * by cl_input.c, whose events it feeds. A drop during a game starts a second program, so it is tested without one
 * (games/warcraft-3/tests/test_client_replay_open.c). */
static PATHSTR test_replay_arg, test_replay_map_arg;
static void CL_TestReplay_f(void) { snprintf(test_replay_arg, sizeof(test_replay_arg), "%s", Cmd_Argv(1)); }
static void CL_TestReplayMap_f(void) { snprintf(test_replay_map_arg, sizeof(test_replay_map_arg), "%s", Cmd_Argv(1)); }

TEST(client_input, a_replay_dropped_at_the_menu_plays_and_is_not_imported) {
    static cstring_t const files[] = {
        "/home/anna/replays/Late.owr",
        "/home/anna/My replays/a\";quit;\".OWR", /* a name is one word, whatever it holds */
        "C:\\Users\\Anna\\My replays\\\\Late.owr",
        "/home/anna//replays/Late;1.owr",
    };
    struct client_state *old = MemAlloc(sizeof(cl));
    struct client_static const old_cls = cls;
    refExport_t const old_re = re;
    __typeof__(input) const old_input = input;
    memcpy(old, &cl, sizeof(cl)), memset(&cl, 0, sizeof(cl)), memset(&input, 0, sizeof(input));
    cls.key_dest = key_menu, cls.state = ca_disconnected;
    re.GetWindowSize = CL_TestWindowSize;
    T_ASSERT(!Cmd_Exists("replay") && !Cmd_Exists("menu_map_imported"));
    Cmd_AddCommand("replay", CL_TestReplay_f), Cmd_AddCommand("menu_map_imported", CL_TestReplayMap_f);
    FOR_LOOP(i, sizeof(files) / sizeof(*files)) {
        test_replay_arg[0] = test_replay_map_arg[0] = '\0';
        test_drop_events[0] = (SDL_Event){ .drop = { .type = SDL_DROPFILE, .file = SDL_strdup(files[i]) } };
        test_drop_cursor = 0, test_drop_count = 1;
        CL_InputEvents(CL_TestPollDropEvents);
        Cbuf_Execute();
        T_STREQ(test_replay_arg, files[i]);
        T_STREQ(test_replay_map_arg, "");
    }
    Cmd_RemoveCommand("replay"), Cmd_RemoveCommand("menu_map_imported");
    memcpy(&cl, old, sizeof(cl));
    MemFree(old);
    cls = old_cls, re = old_re, input = old_input;
}
