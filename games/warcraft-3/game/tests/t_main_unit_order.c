#ifdef BZ_TESTS
/* Which selected unit acts for its subgroup: casts a Unique Cast spell from the command card, shows its card and
 * portrait (#743). Measured 2026-12-13 in 1.29.2: Footman B0 was made, then B1 took a removed unit's handle
 * (GetHandleId 1048689, below B0's 1048690), then B2; selected B2, B0, B1 by SelectUnit, the Unique Cast Channel's
 * hotkey made B1 cast. With the earlier probes (B0 cast when selected first and when selected last) the caster is the
 * subgroup's lowest handle, not the first made nor the first or last selected. Our unit handles are edict numbers.
 * We took the first selected. See docs/games/warcraft-3/spell-cast-phases.md#channel-options. */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static edict_t *MU_Unit(uint32_t class_id, float x) {
    edict_t *ent = alloc_test_unit(class_id, x, 512.0f);
    ent->s.player = 0, ent->svflags |= SVF_MONSTER;
    return ent;
}

TEST(wc3_main_unit_order, the_subgroups_lowest_handle_acts_whatever_the_selection_order) {
    gameClient_t *client = &game.clients[0];
    edict_t *foot[3], *knight[2];

    reset_entities(); setup_test_world();
    client->ps.number = 0, g_edicts[0].client = client;
    FOR_LOOP(i, 3) foot[i] = MU_Unit(MAKEFOURCC('h','f','o','o'), 512.0f + 96.0f * i);
    FOR_LOOP(i, 2) knight[i] = MU_Unit(MAKEFOURCC('h','k','n','i'), 900.0f + 96.0f * i);
    T_ASSERT(foot[0] < foot[1] && foot[1] < foot[2] && knight[0] < knight[1]);
    G_SelectEntity(client, foot[2]);
    G_SelectEntity(client, foot[0]);
    G_SelectEntity(client, foot[1]);
    T_ASSERT(G_GetMainSelectedUnit(client) == foot[0]);
    /* Without foot[0] the next handle of the Footmen acts. */
    G_DeselectEntity(client, foot[0]);
    T_ASSERT(G_GetMainSelectedUnit(client) == foot[1]);
    /* A new selection that starts with the later Knight: the lower Knight acts, a Footman between them changes nothing. */
    FOR_LOOP(i, 3) G_DeselectEntity(client, foot[i]);
    G_SelectEntity(client, knight[1]);
    G_SelectEntity(client, foot[0]);
    G_SelectEntity(client, knight[0]);
    T_ASSERT(G_GetMainSelectedUnit(client) == knight[0]);
    g_edicts[0].client = NULL;
    reset_entities(); setup_test_world();
}

#endif
