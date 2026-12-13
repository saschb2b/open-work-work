#ifdef BZ_TESTS
/*
 * t_idle_worker_classification.c — the idle-worker button lists the units classified Worker, nothing else.
 *
 * Hero Line Wars 9.3 gives each player a Wisp (ewsp) whose map data clears its abilities, build list and upgrades but
 * keeps the Wisp's Worker ("peon") classification. 1.29.2 shows the idle-worker button with a count of 1 for it while
 * it stands; ours showed none, because a worker had to have a build list or Harvest (Ahar). The other way round,
 * Wintermaul DV 4's builder (a build list, classification cleared) gets no button in 1.29.2, and neither do a probe
 * map's Peasant with its classification cleared or a Ghoul (Harvest only); a Footman the probe classified Worker does.
 */
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

TEST(wc3_idle_worker_classification, a_standing_worker_without_builds_or_harvest_is_idle) {
    gameClient_t *client = &game.clients[0];
    UnitProfile_t profile;
    UnitBalance_t balance;
    UnitAbilities_t abilities;
    edict_t *wisp;

    reset_entities();
    setup_test_world();
    client->ps.number = 0, client->connected = true, g_edicts[0].client = client;
    wisp = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 96.0f, 96.0f);
    T_NOT_NULL(wisp);
    if (!wisp) return;
    wisp->svflags |= SVF_MONSTER, wisp->s.player = 0;
    T_NOT_NULL(wisp->data.UnitProfile);
    T_NOT_NULL(wisp->data.UnitBalance);
    T_NOT_NULL(wisp->data.UnitAbilities);
    if (!wisp->data.UnitProfile || !wisp->data.UnitBalance || !wisp->data.UnitAbilities) return;
    profile = *wisp->data.UnitProfile, balance = *wisp->data.UnitBalance, abilities = *wisp->data.UnitAbilities;
    profile.builds = "hhou", abilities.abilList = "Ahar", balance.type = "";
    wisp->data.UnitProfile = &profile, wisp->data.UnitBalance = &balance, wisp->data.UnitAbilities = &abilities;
    wisp->stand = unit_stand;
    unit_stand(wisp);
    /* A builder and harvester that is not classified Worker (Wintermaul's builder, the probe's Peasant): no button. */
    T_ASSERT(!G_UnitShowsIdleWorkerShortcut(client, wisp));
    /* Classified Worker with neither (Hero Line Wars' Wisp): the button. */
    profile.builds = "", abilities.abilList = "", balance.type = "peon";
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(client, wisp));
}
#endif
