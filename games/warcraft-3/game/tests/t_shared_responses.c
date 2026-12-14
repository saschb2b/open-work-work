#ifdef BZ_TESTS
/*
 * t_shared_responses.c — a unit's reply to a click or an order plays on the machine that clicked (issue #1391, the
 * co-op campaign, docs/games/warcraft-3/coop-campaign.md). The reply is queued while the guest's command runs and
 * played in the next frame, when no machine acts, so it went to both machines of the shared seat. The queue now keeps
 * the view that acted and plays the reply addressed to it (game_import.UnicastView); a reply the game queues on its
 * own still reaches every machine.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define TSR_SOUND 41 // sound index; any registered slot, the reply the test queues

static struct {
    __typeof__(gi.UnicastView) unicast_view;
    gameTestMedia_t media;
    int32_t addressed; /* the view gi.UnicastView last named, -1 none */
    int32_t heard;     /* the view addressed when the reply played, -2 not played */
} tsr;

static void tsr_unicast_view(edict_t *ent, int32_t view) { tsr.addressed = view, tsr.unicast_view(ent, view); }

static void tsr_emit(vec3_t const *pos, edict_t *ent, int channel, int sound, float vol, float att, float ofs, soundPolicy_t const *policy) {
    (void)pos, (void)ent, (void)channel, (void)vol, (void)att, (void)ofs;
    if (sound == TSR_SOUND && policy && policy->request) tsr.heard = tsr.addressed;
}

static edict_t *tsr_begin(void) {
    edict_t *clent = &g_edicts[0];
    setup_test_world();
    G_ResetClientViews();
    G_ResetSelectionSoundState();
    clent->client->connected = true, clent->client->ps.number = 0;
    tsr.unicast_view = gi.UnicastView, tsr.media = game_test_media;
    gi.UnicastView = tsr_unicast_view, game_test_media.SoundPolicy = tsr_emit;
    tsr.addressed = -1, tsr.heard = -2;
    return clent;
}

static void tsr_end(void) {
    gi.UnicastView = tsr.unicast_view, game_test_media = tsr.media;
    G_ResetSelectionSoundState();
    G_ResetClientViews();
}

/* The reply queued in `view`'s command (as a select or an order queues it), heard in the next entity pass. */
static int32_t tsr_reply(edict_t *clent, int32_t view, edict_t *unit) {
    tsr.heard = -2;
    if (view >= 0) globals.ClientView(clent, (uint32_t)view, CLIENT_VIEW_ENTER);
    T_ASSERT(G_QueueUnitResponseSound(unit, TSR_SOUND));
    if (view >= 0) globals.ClientView(clent, (uint32_t)view, CLIENT_VIEW_EXIT);
    G_RunEntities();
    G_ClearUnitResponses(unit);
    return tsr.heard;
}

TEST(wc3_shared_responses, a_reply_plays_on_the_machine_that_clicked) {
    edict_t *clent = tsr_begin();
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 64);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER;

    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER); /* the guest's machine has acted before: it has a view */
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    T_EQ(tsr_reply(clent, 1, unit), 1);  /* the guest's click: the guest's machine alone */
    T_EQ(tsr_reply(clent, 0, unit), 0);  /* the host's click: the host's machine alone */
    T_EQ(tsr_reply(clent, -1, unit), -1); /* queued by the game itself: every machine */
    T_EQ(tsr.addressed, -1);              /* and what the game sends after goes to every machine again */
    tsr_end();
}
#endif
