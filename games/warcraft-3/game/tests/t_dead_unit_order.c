#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* #1989: a dead unit has no current order. 1.29.2 (tools/parity/probes/dead-order.j) read GetUnitCurrentOrder 0 on a
 * unit killed while it moved, built, patrolled or attacked: right after KillUnit, inside the death event and 1.5 s
 * later. The engine kept the order it died with, so a dead Peasant read its build order's rawcode. */

static edict_t *duo_unit(void) {
    gameClient_t *client = &game.clients[0];
    edict_t *unit;
    static UnitProfile_t profile = { .builds = "hbar" };

    setup_test_world();
    unit = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), -128.0f, -128.0f);
    unit->data.UnitProfile = &profile;
    unit->s.player = client->ps.number;
    unit->svflags |= SVF_MONSTER;
    unit->movetype = MOVETYPE_STEP;
    unit->stand = unit_stand;
    unit->think = monster_think;
    unit->die = unit_die;
    unit->collision = 16.0f;
    gi.LinkEntity(unit);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return unit;
}

/* Retail case 1: a Peasant killed 1 s into its Altar order read 0, not 'halt'. */
TEST(wc3_dead_unit_order, a_worker_killed_on_its_build_order_reads_no_order) {
    edict_t *worker = duo_unit();
    uint32_t const barracks = MAKEFOURCC('h', 'b', 'a', 'r');
    vec2_t point = { 512.0f, 64.0f };

    T_ASSERT(G_IssueBuildOrder(worker, barracks, &point));
    T_EQ(G_ScriptCurrentOrderId(worker), barracks);
    unit_die(worker, NULL);
    T_EQ(G_ScriptCurrentOrderId(worker), 0);
}

/* Retail cases 0 and 2: a moving and a patrolling Peasant read 0 once killed. */
TEST(wc3_dead_unit_order, a_unit_killed_while_it_moves_or_patrols_reads_no_order) {
    vec2_t point = { 900.0f, -400.0f };
    cstring_t const orders[] = { "move", "patrol" };

    FOR_LOOP(i, 2) {
        edict_t *unit = duo_unit();
        T_ASSERT(unit_issueorder(unit, orders[i], &point));
        T_ASSERT(G_ScriptCurrentOrderId(unit) != 0);
        unit_die(unit, NULL);
        T_EQ(G_ScriptCurrentOrderId(unit), 0);
    }
}
#endif
