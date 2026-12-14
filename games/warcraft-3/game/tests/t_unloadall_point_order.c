#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* #2178: 1.29.2 takes a script's IssuePointOrder(zeppelin, "unloadall", x, y) (tools/parity/probes/unloadall-point.j).
 * On a Zeppelin carrying units it answers true and fires the Zeppelin's point-order event; at its own point the
 * first unit gets a stop event a step later (0.01 s) and is out, the next one Cargo Hold's Dur (0.5 s) after, and
 * the Zeppelin's current order reads unloadall until Dur after the last. At a point 400 away it flies there first.
 * An empty Zeppelin answers false with no event. The engine refused the order. */

#define ULP_DUR 500u // ms; the stock Zeppelin hold's (Sch3) Dur1, the time between two units let out

static char const ulp_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"Dur1\"\n"
    "C;Y2;X1;K\"Sch3\"\nC;Y2;X2;K\"Acar\"\nC;Y2;X3;K\"ground,friend,vuln,invu\"\nC;Y2;X4;K160\nC;Y2;X5;K8\nC;Y2;X6;K0.5\n"
    "C;Y3;X1;K\"Aloa\"\nC;Y3;X2;K\"Aloa\"\nC;Y3;X3;K\"ground,friend,invu,vuln\"\nC;Y3;X4;K80\nC;Y3;X5;K0\nC;Y3;X6;K0\n"
    "C;Y4;X1;K\"Adro\"\nC;Y4;X2;K\"Adro\"\nC;Y4;X3;K\"\"\nC;Y4;X4;K80\nC;Y4;X5;K0\nC;Y4;X6;K0\nE\n";

typedef struct { slkTestData_t *rows, *old; } ulpFix_t;

static void ulp_setup(ulpFix_t *fix) {
    setup_test_world();
    fix->rows = parse_slk_string(ulp_ability_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    level.events.read = level.events.write;
}

static void ulp_done(ulpFix_t *fix) { G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows); }

static edict_t *ulp_unit(uint32_t class_id, float x, UnitAbilities_t const *abilities, float coll) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->data.UnitAbilities = (UnitAbilities_t *)abilities;
    unit->s.player = 0, unit->targtype = TARG_GROUND;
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

static edict_t *ulp_zeppelin(void) {
    static UnitAbilities_t const hold = { .abilList = "Sch3,Aloa,Adro" };
    return ulp_unit(MAKEFOURCC('n','z','e','p'), 0.0f, &hold, 48.0f);
}

/* How many order events `unit` fired since the last flush, the last one's order id in *id. */
static uint32_t ulp_events(edict_t *unit, uint32_t *id) {
    uint32_t count = 0;
    for (uint32_t i = level.events.read; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != unit || (evt->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            evt->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)) continue;
        count++;
        if (id) *id = (uint32_t)evt->value;
    }
    return count;
}

static void ulp_flush(void) { level.events.read = level.events.write; }

static void ulp_run(uint32_t ms) {
    for (uint32_t end = level.time + ms; level.time < end;) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

TEST(wc3_unloadall_point_order, at_its_own_point_it_lets_each_unit_out_with_a_stop) {
    ulpFix_t fix;
    edict_t *zep, *a, *b;
    uint32_t id = 0;

    ulp_setup(&fix);
    zep = ulp_zeppelin();
    a = ulp_unit(MAKEFOURCC('h','f','o','o'), 100.0f, NULL, 31.0f);
    b = ulp_unit(MAKEFOURCC('h','f','o','o'), -100.0f, NULL, 31.0f);
    T_ASSERT(S_CargoTryLoad(zep, a) && S_CargoTryLoad(zep, b));
    level.time = 1000;
    ulp_flush();
    T_ASSERT(G_IssueUnitPointOrder(zep, "unloadall", &zep->s.origin2, false, 0, 0.0f));
    T_EQ(ulp_events(zep, &id), 1u);
    T_EQ(id, G_OrderId("unloadall"));
    T_EQ(ulp_events(a, NULL) + ulp_events(b, NULL), 0u); /* the first unit's stop comes a step later */
    T_EQ(G_GetCargo(zep)->count, 2u);
    ulp_run(FRAMETIME);
    T_EQ(G_GetCargo(zep)->count, 1u);
    T_EQ(ulp_events(a, &id), 1u); /* the first loaded comes out first */
    T_EQ(id, G_OrderId("stop"));
    T_EQ(ulp_events(b, NULL), 0u);
    ulp_run(ULP_DUR);
    T_ASSERT(!G_GetCargo(zep) || G_GetCargo(zep)->count == 0);
    T_EQ(ulp_events(a, NULL) + ulp_events(b, NULL), 2u);
    T_EQ(G_GetCurrentOrderId(zep), G_OrderId("unloadall")); /* until Dur after the last */
    ulp_run(ULP_DUR);
    T_EQ(G_GetCurrentOrderId(zep), 0u);
    ulp_done(&fix);
}

TEST(wc3_unloadall_point_order, an_empty_transport_refuses_it) {
    ulpFix_t fix;
    edict_t *zep;

    ulp_setup(&fix);
    zep = ulp_zeppelin();
    ulp_flush();
    T_ASSERT(!G_IssueUnitPointOrder(zep, "unloadall", &zep->s.origin2, false, 0, 0.0f));
    T_EQ(ulp_events(zep, NULL), 0u);
    ulp_done(&fix);
}

TEST(wc3_unloadall_point_order, at_a_point_away_it_flies_there_first) {
    vec2_t const point = { 400.0f, 0.0f };
    ulpFix_t fix;
    edict_t *zep, *a;

    ulp_setup(&fix);
    zep = ulp_zeppelin();
    a = ulp_unit(MAKEFOURCC('h','f','o','o'), 100.0f, NULL, 31.0f);
    T_ASSERT(S_CargoTryLoad(zep, a));
    level.time = 1000;
    T_ASSERT(G_IssueUnitPointOrder(zep, "unloadall", &point, false, 0, 0.0f));
    ulp_run(FRAMETIME);
    T_EQ(G_GetCargo(zep)->count, 1u); /* not yet */
    while (level.time < 4000 && G_GetCargo(zep) && G_GetCargo(zep)->count) ulp_run(FRAMETIME);
    T_ASSERT(!G_GetCargo(zep) || G_GetCargo(zep)->count == 0);
    T_ASSERT(zep->s.origin2.x > 300.0f);
    T_EQ(G_GetCurrentOrderId(zep), G_OrderId("unloadall")); /* until Dur after the last */
    ulp_run(ULP_DUR + FRAMETIME);
    T_EQ(G_GetCurrentOrderId(zep), 0u);
    ulp_done(&fix);
}
#endif
