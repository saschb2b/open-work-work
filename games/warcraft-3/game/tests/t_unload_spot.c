#ifdef BZ_TESTS
#include "t_utils.h"

/* #2179: where a script's unloadall puts the units (tools/parity/probes/unload-spot.j and unloadall-point.j). 1.29.2
 * let a Zeppelin's Footman out on the order's point: 50 west of the Zeppelin when the point was within Drop's range
 * (Adro 80), and on a point 400 east, or 300 east and 300 north, after the Zeppelin had flown only until the point was
 * within that range (it stopped 77 short). A single unit's unload put it on the Zeppelin's own spot, as the engine
 * does. The engine let unloadall's units out on the Zeppelin's spot, and flew onto the point first. */

static char const usp_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"Dur1\"\n"
    "C;Y2;X1;K\"Sch3\"\nC;Y2;X2;K\"Acar\"\nC;Y2;X3;K\"ground,friend,vuln,invu\"\nC;Y2;X4;K160\nC;Y2;X5;K8\nC;Y2;X6;K0.5\n"
    "C;Y3;X1;K\"Aloa\"\nC;Y3;X2;K\"Aloa\"\nC;Y3;X3;K\"ground,friend,invu,vuln\"\nC;Y3;X4;K80\nC;Y3;X5;K0\nC;Y3;X6;K0\n"
    "C;Y4;X1;K\"Adro\"\nC;Y4;X2;K\"Adro\"\nC;Y4;X3;K\"\"\nC;Y4;X4;K80\nC;Y4;X5;K0\nC;Y4;X6;K0\nE\n";

#define USP_DROP_RANGE 80.0f // world units; Adro's Rng1 above, how near the point the Zeppelin flies
#define USP_STEP 30.0f // world units; more than one 0.1 s step at 270 a second

typedef struct { slkTestData_t *rows, *old; edict_t *zep, *foot; } uspFix_t;

static edict_t *usp_unit(uint32_t class_id, float x, UnitAbilities_t const *abilities, float coll) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->data.UnitAbilities = (UnitAbilities_t *)abilities;
    unit->s.player = 0, unit->targtype = TARG_GROUND, unit->svflags |= SVF_MONSTER, unit->movetype = MOVETYPE_STEP;
    unit->stand = unit_stand, unit->think = monster_think, unit->unitinfo.MoveSpeed = 270, unit->collision = coll;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

/* A Zeppelin at the origin carrying one Footman. */
static void usp_setup(uspFix_t *f) {
    static UnitAbilities_t const hold = { .abilList = "Sch3,Aloa,Adro" };
    setup_test_world();
    f->rows = parse_slk_string(usp_ability_slk), f->old = G_SetSLKRows("AbilityData", f->rows);
    f->zep = usp_unit(MAKEFOURCC('n','z','e','p'), 0.0f, &hold, 48.0f);
    f->foot = usp_unit(MAKEFOURCC('h','f','o','o'), 100.0f, NULL, 31.0f);
    T_ASSERT(S_CargoTryLoad(f->zep, f->foot));
    level.time = 1000;
}

static void usp_done(uspFix_t *f) { G_SetSLKRows("AbilityData", f->old), free_slk_rows(f->rows); }

/* Runs until the Footman is out or 4 s have passed. */
static void usp_run(uspFix_t *f) {
    for (uint32_t end = level.time + 4000; level.time < end && S_CargoTransportForUnit(f->foot);) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

TEST(wc3_unload_spot, unloadall_within_drop_range_lets_the_unit_out_on_the_point) {
    vec2_t const point = { -50.0f, 0.0f };
    uspFix_t f;
    usp_setup(&f);
    T_ASSERT(G_IssueUnitPointOrder(f.zep, "unloadall", &point, false, 0, 0.0f));
    usp_run(&f);
    T_NULL(S_CargoTransportForUnit(f.foot));
    T_FEQ(f.zep->s.origin2.x, 0.0f, 0.5f); /* it stays */
    T_FEQ(f.foot->s.origin2.x, point.x, 1.0f);
    T_FEQ(f.foot->s.origin2.y, point.y, 1.0f);
    usp_done(&f);
}

TEST(wc3_unload_spot, unloadall_far_away_flies_into_drop_range_and_lets_the_unit_out_on_the_point) {
    vec2_t const point = { 400.0f, 0.0f };
    uspFix_t f;
    float gap;
    usp_setup(&f);
    T_ASSERT(G_IssueUnitPointOrder(f.zep, "unloadall", &point, false, 0, 0.0f));
    usp_run(&f);
    T_NULL(S_CargoTransportForUnit(f.foot));
    gap = Vector2_distance(&f.zep->s.origin2, &point);
    T_ASSERT(gap <= USP_DROP_RANGE + 0.5f); /* stopped once the point was within Drop's range */
    T_ASSERT(gap > USP_DROP_RANGE - USP_STEP); /* not flown onto it */
    T_FEQ(f.foot->s.origin2.x, point.x, 1.0f);
    T_FEQ(f.foot->s.origin2.y, point.y, 1.0f);
    usp_done(&f);
}
#endif
