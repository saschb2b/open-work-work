#ifdef BZ_TESTS
#include "t_utils.h"

/* #1813: 1.29.2 refuses a ward spell (Sentry Ward, Healing Ward, Stasis Trap, Serpent Ward) aimed at a point whose
 * terrain pathing is unwalkable, as IsTerrainPathable(WALKABILITY) answers it: IssuePointOrder returns false and no
 * mana is spent. Trees, units and structures under the point don't refuse it, and Blizzard takes the same points
 * (tools/parity/probes/ward-target-pathing.j). The fixture rows are not stock: only UnitID and range matter here. */

#define WTP_FOOT MAKEFOURCC('h', 'f', 'o', 'o') // fixture ward UnitID; any spawnable unit
#define WTP_DOC MAKEFOURCC('o', 'd', 'o', 'c')  // caster class; its abilities come from ranks[] below

static char const wtp_slk[] =
    "ID;PWXL;N;EBB;Y5;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Rng1\"\n"
    "C;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"UnitID1\"\nC;Y1;X7;K\"Cost1\"\n"
    "C;Y2;X1;K\"Aeye\"\nC;Y2;X2;K\"Aeye\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"500\"\nC;Y2;X5;K\"20\"\nC;Y2;X6;K\"hfoo\"\n"
    "C;Y2;X7;K\"10\"\n"
    "C;Y3;X1;K\"Ahwd\"\nC;Y3;X2;K\"Ahwd\"\nC;Y3;X3;K\"1\"\nC;Y3;X4;K\"500\"\nC;Y3;X5;K\"20\"\nC;Y3;X6;K\"hfoo\"\n"
    "C;Y3;X7;K\"10\"\n"
    "C;Y4;X1;K\"Asta\"\nC;Y4;X2;K\"Asta\"\nC;Y4;X3;K\"1\"\nC;Y4;X4;K\"500\"\nC;Y4;X5;K\"20\"\nC;Y4;X6;K\"hfoo\"\n"
    "C;Y4;X7;K\"10\"\n"
    "C;Y5;X1;K\"Arsw\"\nC;Y5;X2;K\"Arsw\"\nC;Y5;X3;K\"1\"\nC;Y5;X4;K\"500\"\nC;Y5;X5;K\"20\"\nC;Y5;X6;K\"hfoo\"\n"
    "C;Y5;X7;K\"10\"\nE\n";

static uint32_t const wtp_codes[] = {
    MAKEFOURCC('A', 'e', 'y', 'e'),
    MAKEFOURCC('A', 'h', 'w', 'd'),
    MAKEFOURCC('A', 's', 't', 'a'),
    MAKEFOURCC('A', 'r', 's', 'w'),
};

static uint32_t wtp_wards(void) {
    uint32_t n = 0;
    FILTER_EDICTS(e, e->inuse && e->class_id == WTP_FOOT) n++;
    return n;
}

TEST(wc3_ward_target_pathing, a_ward_aimed_at_unwalkable_terrain_is_refused) {
    vec2_t const wall = { 48, 48 }, open = { 112, 48 };
    slkTestData_t *rows, *old;
    edict_t *doc;

    reset_entities(); setup_test_world(); level.time = 1000;
    rows = parse_slk_string(wtp_slk), old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_SetTerrainPathable(&wall, WC3_PATH_UNWALKABLE, true));
    FOR_LOOP(i, sizeof(wtp_codes) / sizeof(*wtp_codes)) {
        doc = alloc_test_unit(WTP_DOC, 0, 0);
        doc->svflags |= SVF_MONSTER, doc->targtype = TARG_GROUND;
        doc->health.value = doc->health.max_value = 500, doc->mana.value = doc->mana.max_value = 500;
        doc->unit_state->ranks[0] = MAKE(heroability_t, .code = wtp_codes[i], .level = 1);
        T_ASSERT(!S_CastPointTargetSpell(doc, wtp_codes[i], &wall));
        T_FEQ(doc->mana.value, 500.0f, .001f);
        T_EQ(wtp_wards(), (uint32_t)i);
        T_ASSERT(S_CastPointTargetSpell(doc, wtp_codes[i], &open));
        T_EQ(wtp_wards(), (uint32_t)i + 1);
        G_FreeEdict(doc);
    }
    T_ASSERT(G_SetTerrainPathable(&wall, WC3_PATH_UNWALKABLE, false));
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
