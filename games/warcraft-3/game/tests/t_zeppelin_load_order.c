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

static char const zlo_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y2;X1;K\"Sch3\"\nC;Y2;X2;K\"Acar\"\nC;Y2;X3;K\"ground,friend,vuln,invu\"\nC;Y2;X4;K160\nC;Y2;X5;K8\n"
    "C;Y3;X1;K\"Aloa\"\nC;Y3;X2;K\"Aloa\"\nC;Y3;X3;K\"ground,friend,invu,vuln\"\nC;Y3;X4;K80\nC;Y3;X5;K0\n"
    "C;Y4;X1;K\"Adro\"\nC;Y4;X2;K\"Adro\"\nC;Y4;X3;K\"\"\nC;Y4;X4;K80\nC;Y4;X5;K0\n"
    "C;Y5;X1;K\"Adef\"\nC;Y5;X2;K\"Adef\"\nC;Y5;X3;K\"\"\nC;Y5;X4;K0\nC;Y5;X5;K0\nE\n";

typedef struct { slkTestData_t *rows, *old; } zloFix_t;

static void zlo_setup(zloFix_t *fix) {
    setup_test_world();
    fix->rows = parse_slk_string(zlo_ability_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    level.events.read = level.events.write;
}

static void zlo_done(zloFix_t *fix) { G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows); }

static edict_t *zlo_unit(uint32_t class_id, float x, uint32_t player, UnitAbilities_t const *abilities, float coll) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->data.UnitAbilities = (UnitAbilities_t *)abilities;
    unit->s.player = player, unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->movetype = MOVETYPE_STEP;
    unit->stand = unit_stand;
    unit->think = monster_think;
    unit->unitinfo.MoveSpeed = 270;
    unit->collision = coll;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static edict_t *zlo_zeppelin(void) {
    static UnitAbilities_t const hold = { .abilList = "Sch3,Aloa,Adro" };
    return zlo_unit(MAKEFOURCC('n','z','e','p'), 0.0f, 0, &hold, 48.0f);
}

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
    T_ASSERT(G_IssueUnitTargetOrder(zep, "unload", foot, false, 0));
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
