/* What the keys held as a drag box ends add to its command: Shift "queue" (the box joins the selection), Ctrl "all" (it
 * takes the units an option of the player's leaves out: docs/games/warcraft-3/selection-rules.md). */
TEST(client_input, a_drag_box_says_which_modifiers_are_held) {
    static struct {
        SDL_Keymod mods;
        cstring_t tail;
        uint32_t words; /* of the command parser's tokens; the box sends so many units fewer */
    } const boxes[] = {
        { KMOD_NONE, " box", 1 },
        { KMOD_LCTRL, " box all", 2 },
        { KMOD_RCTRL, " box all", 2 },
        { KMOD_RSHIFT, " box queue", 2 },
        { KMOD_LSHIFT | KMOD_LCTRL, " box queue all", 3 },
        { KMOD_LALT | KMOD_NUM, " box", 1 },
    };
    __typeof__(input) const old_input = input;
    __typeof__(cl.selection) const old_selection = cl.selection;
    refExport_t const old_renderer = re;
    sizeBuf_t const old_message = cls.netchan.message;
    int const old_state = cls.state, old_dest = cls.key_dest, old_ui = cl.playerstate.client_ui_state;
    int const old_limit = Cvar_Integer("cl_selection_limit", 64);
    SDL_Keymod const old_mods = SDL_GetModState();
    uint32_t candidates[MAX_SELECTED_ENTITIES];
    char command[512];

    Cvar_Set("cl_selection_limit", "24");
    FOR_LOOP(i, sizeof(boxes) / sizeof(*boxes)) {
        CL_TestMarqueeRelease(70, 0, NULL, boxes[i].mods, command);
        T_ASSERT(CL_TestCutTail(command, boxes[i].tail));
        T_EQ(CL_TestSelectCandidates(command, candidates, MAX_SELECTED_ENTITIES), CL_SELECTION_CANDIDATE_LIMIT - boxes[i].words);
    }

    input = old_input;
    cl.selection = old_selection;
    re = old_renderer;
    cls.netchan.message = old_message;
    cls.state = old_state;
    cls.key_dest = old_dest;
    cl.playerstate.client_ui_state = old_ui;
    Cvar_SetValue("cl_selection_limit", old_limit);
    SDL_SetModState(old_mods);
}
