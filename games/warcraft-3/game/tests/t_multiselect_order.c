#ifdef BZ_TESTS
/* The multiselect panel's order among units of one type (#806). Measured 2026-12-13 in 1.29.2 (probes ms1, ms2:
 * Footmen in a row, each with its own life, read from the panel's health bars at 800x600): the order is the units'
 * creation order, whatever order SelectUnit took them in and whichever way the box was drawn; a Footman made after
 * one was removed takes the removed one's place, though its handle is new. Ours is edict order, which is creation
 * order with a freed slot reused (G_Spawn). See docs/games/warcraft-3/selection-rules.md. */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define MO_FOOTMAN MAKEFOURCC('h','f','o','o')

static edict_t *mo_unit(int p) {
    edict_t *ent = alloc_test_unit(MO_FOOTMAN, 512.0f + 150.0f * (float)p, 512.0f);
    ent->s.player = 0, ent->svflags |= SVF_MONSTER;
    return ent;
}

/* True when the panel lists exactly `want` (count entries). */
static bool mo_panel_is(gameClient_t *client, edict_t *const *want, uint32_t count) {
    edict_t *out[12];
    uint32_t const n = G_GetOrderedSelectedUnits(client, out, 12);
    if (n != count) return false;
    FOR_LOOP(i, n) if (out[i] != want[i]) return false;
    return true;
}

static void mo_select(gameClient_t *client, edict_t *const *pu, int const *order, uint32_t count) {
    FOR_LOOP(i, 6) if (pu[i]) G_DeselectEntity(client, pu[i]);
    FOR_LOOP(i, count) G_SelectEntity(client, pu[order[i]]);
}

TEST(wc3_multiselect_order, one_types_units_list_in_creation_order) {
    static int const made[5] = { 3, 1, 4, 0, 2 }; /* probe ms2's creation order of the row's positions */
    static int const orders[3][5] = { { 0, 1, 2, 3, 4 }, { 3, 0, 4, 1, 2 }, { 1, 4, 2, 0, 3 } };
    gameClient_t *client = &game.clients[0];
    edict_t *pu[6] = { 0 };

    reset_entities(); setup_test_world();
    client->ps.number = 0, g_edicts[0].client = client;
    FOR_LOOP(i, 5) pu[made[i]] = mo_unit(made[i]);
    FOR_LOOP(i, 3) {
        mo_select(client, pu, orders[i], 5);
        T_ASSERT(mo_panel_is(client, (edict_t *[]){ pu[3], pu[1], pu[4], pu[0], pu[2] }, 5));
    }
    /* Remove the third made and make a new one where it stood: it lists third again, as in 1.29.2. */
    G_DeselectEntity(client, pu[4]);
    G_FreeEdict(pu[4]);
    level.time += 3000;
    pu[4] = mo_unit(4);
    mo_select(client, pu, orders[0], 5);
    T_ASSERT(mo_panel_is(client, (edict_t *[]){ pu[3], pu[1], pu[4], pu[0], pu[2] }, 5));
    g_edicts[0].client = NULL;
    reset_entities(); setup_test_world();
}

#endif
