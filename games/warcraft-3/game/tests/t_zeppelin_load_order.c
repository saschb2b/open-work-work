#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* #1687: 1.29.2 takes a script's IssueTargetOrder(zeppelin, "load", unit) (tools/parity/probes/zeppelin-load.j). The
 * native answers true and the Zeppelin's load event fires; its current order reads load while it flies to the Footman,
 * which stands (its order stays none); 152 to 156 from it the Footman gets stop and undefend events and is loaded and
 * hidden, and the Zeppelin's current order reads none. An enemy unit is refused with no event. "unload" on a carried
 * Footman answers true and fires the Zeppelin's event; a step later (0.01 s) the Footman gets a stop and is out by the
 * next 0.05 s tick, and the Zeppelin's order reads none. The engine refused both orders. */

#include "t_zeppelin_fixture.h"

/* The order events of `unit` queued since the last call, as "name name ..." in out; empties the queue. */
static void zlo_events(edict_t *unit, char *out, size_t size) {
    out[0] = 0;
    for (uint32_t i = level.events.read; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != unit || (evt->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            evt->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && evt->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER))
            continue;
        strlcat(out, G_OrderId2String((uint32_t)evt->value), size);
        strlcat(out, " ", size);
    }
}

static void zlo_flush(void) { level.events.read = level.events.write; }

TEST(wc3_zeppelin_load_order, a_load_order_flies_to_the_unit_and_takes_it) {
    static UnitAbilities_t const defend = { .abilList = "Adef" };
    char seen[128];
    zloFix_t fix;
    edict_t *zep, *foot;
    uint32_t frames = 0;

    zlo_setup(&fix);
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"));
    zep = zlo_zeppelin();
    foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 350.0f, 0, &defend, 31.0f);
    zlo_flush();
    T_ASSERT(G_IssueUnitTargetOrder(zep, "load", foot, false, 0));
    zlo_events(zep, seen, sizeof(seen));
    T_STREQ(seen, "load ");
    T_EQ(G_GetCurrentOrderId(zep), G_OrderId("load"));
    T_EQ(G_GetCurrentOrderId(foot), 0u);
    zlo_flush();
    while (frames++ < 100 && S_CargoTransportForUnit(foot) != zep) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_EQ(S_CargoTransportForUnit(foot), zep);
    T_ASSERT(foot->s.renderfx & RF_HIDDEN);
    T_FEQ(Vector2_distance(&zep->s.origin2, &foot->s.origin2), 159.0f, 0.5f); /* Aloa's 80 and both collisions */
    T_FEQ(foot->s.origin2.x, 350.0f, 0.01f); /* the Footman stood */
    zlo_events(foot, seen, sizeof(seen));
    T_STREQ(seen, "stop undefend ");
    T_EQ(G_GetCurrentOrderId(zep), 0u);
    T_EQ(G_GetCurrentOrderId(foot), 0u);
    G_TestPopAbilityConfig();
    zlo_done(&fix);
}

/* #3037: 1.29.2's Zeppelin takes a script's smart at an own Footman the same way, its order reading smart on the way. */
TEST(wc3_zeppelin_load_order, a_smart_order_takes_the_unit_too) {
    char seen[128];
    zloFix_t fix;
    uint32_t frames = 0;

    zlo_setup(&fix);
    edict_t *zep = zlo_zeppelin(), *foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 350.0f, 0, NULL, 31.0f);
    zlo_flush();
    T_ASSERT(G_IssueUnitTargetOrder(zep, "smart", foot, false, 0));
    zlo_events(zep, seen, sizeof(seen));
    T_STREQ(seen, "smart ");
    T_EQ(G_GetCurrentOrderId(zep), G_OrderId("smart"));
    while (frames++ < 100 && S_CargoTransportForUnit(foot) != zep) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_EQ(S_CargoTransportForUnit(foot), zep);
    T_EQ(G_GetCurrentOrderId(zep), 0u);
    zlo_done(&fix);
}

TEST(wc3_zeppelin_load_order, an_enemy_unit_is_refused) {
    char seen[128];
    zloFix_t fix;
    edict_t *zep, *foot;

    zlo_setup(&fix);
    zep = zlo_zeppelin();
    foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 300.0f, 1, NULL, 31.0f);
    zlo_flush();
    T_ASSERT(!G_IssueUnitTargetOrder(zep, "load", foot, false, 0));
    zlo_events(zep, seen, sizeof(seen));
    T_STREQ(seen, "");
    T_EQ(S_CargoTransportForUnit(foot), NULL);
    zlo_done(&fix);
}

TEST(wc3_zeppelin_load_order, an_unload_order_lets_the_unit_out) {
    char seen[128];
    zloFix_t fix;
    edict_t *zep, *foot;

    zlo_setup(&fix);
    zep = zlo_zeppelin();
    foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 0, NULL, 31.0f);
    T_ASSERT(S_CargoTryLoad(zep, foot));
    zlo_flush();
    T_ASSERT(G_IssueTargetOrderById(zep, G_OrderId("unload"), foot));
    zlo_events(zep, seen, sizeof(seen));
    T_STREQ(seen, "unload ");
    zlo_events(foot, seen, sizeof(seen));
    T_STREQ(seen, ""); /* the Footman's stop comes a step after the Zeppelin's unload */
    T_EQ(S_CargoTransportForUnit(foot), zep);
    level.time += FRAMETIME;
    G_RunEntities();
    zlo_events(foot, seen, sizeof(seen));
    T_STREQ(seen, "stop ");
    T_EQ(G_GetCurrentOrderId(zep), 0u);
    T_EQ(S_CargoTransportForUnit(foot), NULL);
    T_ASSERT(!(foot->s.renderfx & RF_HIDDEN));
    zlo_done(&fix);
}
#endif
