#ifdef BZ_TESTS
/*
 * t_shared_cinematic_skip.c — on a shared co-op seat only the host's Escape skips a cinematic (issue #2137, owner
 * decision 2026-12-14, docs/games/warcraft-3/coop-campaign.md). Both machines play the host's one campaign player, so
 * Escape from either ended the cinematic (CMD_CancelCommand published EVENT_PLAYER_END_CINEMATIC for whichever view
 * sent it) and a guest could skip a scene the host was watching. The guest's Escape is now refused and the guest's
 * machine alone shows a short hint; a seat one machine plays (single player, an ordinary multiplayer game) skips as
 * before.
 */
#include "t_utils.h"
#include "../player/cinematic_skip.h"

/* A cinematic for player 0 whose end (the map's EVENT_PLAYER_END_CINEMATIC handler, as Blizzard.j's skip trigger)
 * gives the interface back: client_ui_state says whether it was skipped. */
static cstring_t const tscs_script =
    "function tscs_end takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call ShowInterface(true, 0.0)\n"
    "  endif\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerEvent(t, Player(0), EVENT_PLAYER_END_CINEMATIC)\n"
    "  call TriggerAddAction(t, function tscs_end)\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call ShowInterface(false, 0.0)\n"
    "  endif\n"
    "endfunction\n";

static edict_t *tscs_begin(void) {
    edict_t *clent = &g_edicts[0];
    setup_test_world();
    G_ResetClientViews();
    clent->client->connected = true, clent->client->ps.number = 0;
    currentplayer = NULL;
    T_ASSERT(run_test_jass(tscs_script));
    T_EQ(clent->client->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    return clent;
}

/* `command` (Escape's "button CmdCancel", or "cancel") sent from the machine of `view`; -1: the seat has one machine,
 * which the server never names. The events it raised run as the frame runs them. */
static void tscs_send(edict_t *clent, int32_t view, uint32_t argc, cstring_t *argv) {
    if (view >= 0) globals.ClientView(clent, (uint32_t)view, CLIENT_VIEW_ENTER);
    globals.ClientCommand(clent, argc, argv);
    if (view >= 0) globals.ClientView(clent, (uint32_t)view, CLIENT_VIEW_EXIT);
    G_RunEvents();
    jass_runevents(level.vm);
}

static void tscs_escape(edict_t *clent, int32_t view) { tscs_send(clent, view, 2, (cstring_t[]){ "button", "CmdCancel" }); }

TEST(wc3_shared_cinematic_skip, only_the_hosts_escape_skips) {
    edict_t *clent = tscs_begin();
    tscs_escape(clent, 1); /* the guest's Escape */
    T_EQ(clent->client->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    tscs_send(clent, 1, 1, (cstring_t[]){ "cancel" }); /* nor the guest's cancel command */
    T_EQ(clent->client->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    tscs_escape(clent, 0); /* the host's */
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(clent->client->ps.client_ui_state, CLIENT_UI_GAME);
    G_ResetClientViews();
}

/* The hint as the game ships it (share/UI/OpenWorkWorkGameStrings.txt, found beside the test program). */
static cstring_t const tscs_text = "Only the host can skip the cinematic.";

/* What the frame's view pass wrote: per addressed view (bit view + 1, bit 0 for none), whether a write carried the
 * hint and whether one went without it. */
static struct {
    __typeof__(gi.UnicastView) unicast_view;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    int32_t addressed;
    bool hint; /* the write in progress has the hint's frame */
    uint32_t with, without;
} tscs;

static void tscs_unicast_view(edict_t *ent, int32_t view) { tscs.addressed = view, tscs.unicast_view(ent, view); }
static void tscs_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && frame->text && !strcmp(frame->text, tscs_text)) tscs.hint = true;
}
static void tscs_unicast(edict_t *ent) {
    (void)ent;
    if (tscs.hint) tscs.with |= 1u << (tscs.addressed + 1);
    else tscs.without |= 1u << (tscs.addressed + 1);
    tscs.hint = false;
}

/* One frame's view pass with its writes captured. */
static void tscs_frame(void) {
    tscs.unicast_view = gi.UnicastView, tscs.write = gi.Write, tscs.unicast = gi.unicast;
    gi.UnicastView = tscs_unicast_view, gi.Write = tscs_write, gi.unicast = tscs_unicast;
    tscs.addressed = -1, tscs.hint = false, tscs.with = tscs.without = 0;
    G_RunClients();
    gi.UnicastView = tscs.unicast_view, gi.Write = tscs.write, gi.unicast = tscs.unicast;
}

/* The hint `view`'s machine would show now. */
static cstring_t tscs_hint(edict_t *clent, uint32_t view) {
    cstring_t hint;
    globals.ClientView(clent, view, CLIENT_VIEW_ENTER);
    hint = G_CinematicSkipHint(clent->client);
    globals.ClientView(clent, view, CLIENT_VIEW_EXIT);
    return hint;
}

TEST(wc3_shared_cinematic_skip, the_guests_machine_alone_shows_the_hint_for_a_while) {
    static char panel[] = "Frame \"FRAME\" \"CinematicPanel\" {\n    SetAllPoints,\n}\n"; /* the fixtures have none */
    edict_t *clent = tscs_begin();
    T_ASSERT(UI_ParseFDF_Buffer("SkipHintCinematicPanel.fdf", panel));
    T_NOT_NULL(hud.cinematic.CinematicPanel = UI_FindFrame("CinematicPanel"));
    tscs_escape(clent, 1);
    T_STREQ(tscs_hint(clent, 1), tscs_text);
    T_NULL(tscs_hint(clent, 0));
    T_NULL(G_CinematicSkipHint(clent->client)); /* nor the game's own writes, which reach every machine */
    tscs_frame();
    T_EQ(tscs.with, 1u << 2);     /* the cinematic layer with the hint went to the guest's machine */
    T_ASSERT(tscs.without & 1u << 1); /* the host's was written without it */
    /* DisplayTextToPlayer's duration for its 37 characters, 6.7 s: still there before, gone after, rewritten */
    level.time += 6600;
    tscs_frame();
    T_STREQ(tscs_hint(clent, 1), tscs_text);
    level.time += 200;
    tscs_frame();
    T_EQ(tscs.with, 0u);
    T_ASSERT(tscs.without & 1u << 2);
    T_NULL(tscs_hint(clent, 1));
    T_EQ(clent->client->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    memset(&hud.cinematic, 0, sizeof(hud.cinematic));
    G_ResetClientViews();
}

TEST(wc3_shared_cinematic_skip, a_seat_one_machine_plays_skips_as_before) {
    edict_t *clent = tscs_begin();
    tscs_escape(clent, -1);
    T_EQ(clent->client->ps.client_ui_state, CLIENT_UI_GAME);
    G_ResetClientViews();
}
#endif
