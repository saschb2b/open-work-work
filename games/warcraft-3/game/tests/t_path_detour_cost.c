#ifdef BZ_TESTS
/*
 * t_path_detour_cost.c — regression tests for Footman Frenzy sustained combat tick-spike fixes (#2775):
 *   1. CM_FindBoundedPathWithBlockers skips already-closed/non-improving neighbours before edge vetos.
 *   2. S_MoveIdleBuildIndex / S_MoveIdleBlocked 16x16 bitmask grid matches linear half-open box & circle checks.
 *   3. G_MapString indexed WTS lookup and self-validating G_NameConfigstring cache match linear behavior and resets.
 *   4. S_CargoCapacity single-pass scan keeps Abun > Acar > Aenc > Amtc priority and removal semantics.
 *   5. S_ShadowMeldActive fast gate returns false for non-melders and admits added abilities / carried items.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../core/g_strings.h"
#include "../skills/s_move_idle.h"
#include "../skills/s_shadowmeld.h"

void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define PDC_CELLS 32 // pathing cells per side; power of two keeps cell centres exact (x + 0.5)
#define PDC_GRID (PDC_CELLS * 2) // half-cell grid indexing every edge midpoint

typedef struct {
    uint32_t edge_hits[PDC_GRID * PDC_GRID];
    uint32_t calls;
    vec2_t ring_center;
    float ring_radius;
} pdcVeto_t;

static bool pdc_blocked(vec2_t const *point, void *opaque) {
    pdcVeto_t *veto = opaque;
    int const hx = (int)floorf(point->x * 2.0f + 0.001f);
    int const hy = (int)floorf(point->y * 2.0f + 0.001f);
    veto->calls++;
    if (hx >= 0 && hy >= 0 && hx < PDC_GRID && hy < PDC_GRID && ((hx & 1) == 0 || (hy & 1) == 0) &&
        fabsf(point->x * 2.0f - (float)hx) < 0.01f && fabsf(point->y * 2.0f - (float)hy) < 0.01f)
        veto->edge_hits[hy * PDC_GRID + hx]++;
    return Vector2_distance(point, &veto->ring_center) < veto->ring_radius;
}

TEST(wc3_path_detour_cost, closed_neighbours_skip_dynamic_edge_veto) {
    static uint8_t cells[PDC_CELLS * PDC_CELLS];
    static pdcVeto_t veto;
    /* Offset from cell centres so post-search segment simplification does not land on cardinal edge midpoints. */
    vec2_t from = { 8.25f, 16.25f }, target = { 20.5f, 16.5f }, points[16];
    pathAccelParams_t params = { &from, &target, 0.0f, CM_PATHING_UNWALKABLE };
    cmRoutePath_t result;
    uint32_t max_mid_hits = 0;

    memset(cells, 0, sizeof(cells));
    memset(&veto, 0, sizeof(veto));
    /* Blocker covers target so the search must expand across open space around it, mirroring a melee clump. */
    veto.ring_center = target;
    veto.ring_radius = 2.2f;
    setup_test_pathmap(PDC_CELLS, PDC_CELLS, cells);

    T_ASSERT(CM_FindBoundedPathWithBlockers(&params, points, 16, &result, pdc_blocked, &veto));
    T_EQ(result.status, CM_ROUTE_PARTIAL);
    T_ASSERT(result.count > 0);
    T_ASSERT(!pdc_blocked(&result.endpoint, &veto));

    FOR_LOOP(i, PDC_GRID * PDC_GRID)
        if (veto.edge_hits[i] > max_mid_hits) max_mid_hits = veto.edge_hits[i];
    /* On a 1-unit cell grid (step=1.0), diagonal edges sample their shared vertex (hx, hy both even) at t=0.5.
     * Two crossing diagonals share one vertex, so each vertex is hit at most twice when reverse edges back to
     * closed cells are skipped (before the fix, reverse edges hit each vertex 4 times). */
    T_ASSERT(max_mid_hits > 0);
    T_ASSERT(max_mid_hits <= 2);
}

TEST(wc3_path_detour_cost, spatial_idle_index_matches_linear_scan_boxes_and_circles) {
    static moveIdleSnapshot_t indexed, linear;
    memset(&indexed, 0, sizeof(indexed));
    /* Fill all 64 blocker slots across an 8x8 cluster with both boxes and circles. */
    FOR_LOOP(i, MOVE_LOCAL_IDLE_BLOCKERS) {
        float const x = (float)(i % 8) * 96.0f - 336.0f;
        float const y = (float)(i / 8) * 96.0f - 336.0f;
        indexed.positions[i] = (vec2_t){ x, y };
        indexed.radii[i] = (i & 1) ? 31.0f : 48.0f;
        indexed.cells[i] = (box2_t){ { x - 32.0f, y - 32.0f }, { x + 32.0f, y + 32.0f } };
    }
    indexed.count = MOVE_LOCAL_IDLE_BLOCKERS;
    indexed.boxes = MOVE_LOCAL_IDLE_BLOCKERS;
    linear = indexed;
    linear.indexed = false;
    S_MoveIdleBuildIndex(&indexed);
    T_ASSERT(indexed.indexed);

    /* Sweep interior, boundary, and exterior points including exact half-open box edges. */
    uint32_t mismatches = 0, blocked_count = 0, clear_count = 0;
    for (int gy = -420; gy <= 420; gy += 16) {
        for (int gx = -420; gx <= 420; gx += 16) {
            vec2_t const p = { (float)gx, (float)gy };
            bool const a = S_MoveIdleBlocked(&p, &indexed);
            bool const b = S_MoveIdleBlocked(&p, &linear);
            if (a != b) mismatches++;
            if (a) blocked_count++; else clear_count++;
        }
    }
    /* Explicit half-open box upper-edge check: min is inside, max is outside when circle radius < box half-width. */
    moveIdleSnapshot_t edge_only;
    memset(&edge_only, 0, sizeof(edge_only));
    edge_only.cells[0] = (box2_t){ { 10.0f, 20.0f }, { 42.0f, 52.0f } };
    edge_only.boxes = 1;
    S_MoveIdleBuildIndex(&edge_only);
    vec2_t const p_min = { 10.0f, 20.0f }, p_max_x = { 42.0f, 20.0f }, p_max_y = { 10.0f, 52.0f };
    T_ASSERT(S_MoveIdleBlocked(&p_min, &edge_only));
    T_ASSERT(!S_MoveIdleBlocked(&p_max_x, &edge_only));
    T_ASSERT(!S_MoveIdleBlocked(&p_max_y, &edge_only));
    T_EQ(mismatches, 0);
    T_ASSERT(blocked_count > 0 && clear_count > 0);
}

TEST(wc3_path_detour_cost, map_string_index_and_name_configstring_cache_match_and_reset) {
    enum { PDC_WTS_COUNT = 24 };
    static mapTrigStr_t nodes[PDC_WTS_COUNT];
    mapInfo_t info;
    memset(&info, 0, sizeof(info));
    memset(nodes, 0, sizeof(nodes));
    FOR_LOOP(i, PDC_WTS_COUNT) {
        /* Node 10 intentionally duplicates id 3 to verify first-entry precedence matches linear scan. */
        nodes[i].id = i == 10 ? 3u : (uint32_t)i * 7u;
        snprintf(nodes[i].text, sizeof(nodes[i].text), "Unit Name %u", (unsigned)i);
        nodes[i].next = i + 1 < PDC_WTS_COUNT ? &nodes[i + 1] : NULL;
    }
    nodes[3].id = 3u;
    info.strings = &nodes[0];

    G_ResetStringCaches();
    T_STREQ(G_MapString(&info, "TRIGSTR_0"), "Unit Name 0");
    T_STREQ(G_MapString(&info, "TRIGSTR_003"), "Unit Name 3"); /* duplicate id 3 keeps first occurrence */
    T_STREQ(G_MapString(&info, "TRIGSTR_161"), "Unit Name 23");
    T_STREQ(G_MapString(&info, "TRIGSTR_99999"), ""); /* these two as 1.29.2 reads them (map-text-codes.j) */
    T_STREQ(G_MapString(&info, "TRIGSTR_3abc"), "Unit Name 3");
    T_STREQ(G_MapString(&info, "Footman"), "Footman");
    G_ResetStringCaches();
    T_STREQ(G_MapString(&info, "TRIGSTR_14"), "Unit Name 2");

    /* Self-validating G_NameConfigstring cache must survive underlying configstring wipes. */
    reset_entities();
    setup_test_world();
    uint16_t const first = G_NameConfigstring("Footman Frenzy Hero");
    T_ASSERT(first > 0);
    T_EQ(G_NameConfigstring("Footman Frenzy Hero"), first);
    uint32_t const cs_slot = CS_GENERAL + ((uint32_t)first - 1u) / ENT_NAMES_PER_CS;
    gi.configstring(cs_slot, "");
    uint16_t const rebuilt = G_NameConfigstring("Footman Frenzy Hero");
    T_ASSERT(rebuilt > 0);
    T_EQ(G_NameConfigstring("Footman Frenzy Hero"), rebuilt);
    G_ResetStringCaches();
}

static char const pdc_ability_slk[] =
    "ID;PWXL;N;E14;Y5;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
    "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\n"
    "C;Y2;X1;K\"Ashm\"\nC;Y2;X2;K\"Ashm\"\nC;Y2;X3;K\"1\"\n"
    "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"0\"\nC;Y2;X7;K\"0\"\nC;Y2;X8;K\"0\"\nC;Y2;X9;K\"1.5\"\n"
    "C;Y3;X1;K\"Acar\"\nC;Y3;X2;K\"Acar\"\nC;Y3;X3;K\"1\"\n"
    "C;Y3;X4;K\"0\"\nC;Y3;X5;K\"0\"\nC;Y3;X6;K\"0\"\nC;Y3;X7;K\"0\"\nC;Y3;X8;K\"0\"\nC;Y3;X9;K\"4\"\n"
    "C;Y4;X1;K\"Amtc\"\nC;Y4;X2;K\"Amtc\"\nC;Y4;X3;K\"1\"\n"
    "C;Y4;X4;K\"0\"\nC;Y4;X5;K\"0\"\nC;Y4;X6;K\"0\"\nC;Y4;X7;K\"0\"\nC;Y4;X8;K\"0\"\nC;Y4;X9;K\"8\"\n"
    "C;Y5;X1;K\"Abun\"\nC;Y5;X2;K\"Abun\"\nC;Y5;X3;K\"1\"\n"
    "C;Y5;X4;K\"0\"\nC;Y5;X5;K\"0\"\nC;Y5;X6;K\"0\"\nC;Y5;X7;K\"0\"\nC;Y5;X8;K\"0\"\nC;Y5;X9;K\"6\"\nE\n";

TEST(wc3_path_detour_cost, shadowmeld_fast_gate_and_cargo_priority_stay_exact) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(pdc_ability_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    G_SetTimeOfDay(22.0f); /* night */
    edict_t *footman = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0.0f, 0.0f);
    T_NOT_NULL(footman);
    footman->s.player = 0;
    footman->svflags |= SVF_MONSTER;
    T_ASSERT(!S_ShadowMeldActive(footman));
    /* Adding Ashm at runtime must bypass the negative abilList cache immediately. */
    T_ASSERT(G_ActorAddSkill(footman, MAKEFOURCC('A', 's', 'h', 'm')));
    T_ASSERT(S_ShadowMeldActive(footman));
    T_ASSERT(G_ActorRemoveSkill(footman, MAKEFOURCC('A', 's', 'h', 'm')));
    T_ASSERT(!S_ShadowMeldActive(footman));

    /* Single-pass S_CargoCapacity preserves Abun > Acar > Amtc priority and skips non-cargo skills. */
    static UnitAbilities_t const ab_wagon = { .abilList = "Adef,Amtc" };
    static UnitAbilities_t const ab_both = { .abilList = "Adef,Amtc,Acar" };
    static UnitAbilities_t const ab_all = { .abilList = "Adef,Amtc,Acar,Abun" };
    UnitAbilities_t const *saved_abils = footman->data.UnitAbilities;
    footman->data.UnitAbilities = &ab_wagon;
    T_EQ(S_CargoCapacity(footman), 8);
    footman->data.UnitAbilities = &ab_both;
    T_EQ(S_CargoCapacity(footman), 4);
    footman->data.UnitAbilities = &ab_all;
    T_EQ(S_CargoCapacity(footman), 6);
    T_ASSERT(G_ActorRemoveSkill(footman, MAKEFOURCC('A', 'b', 'u', 'n')));
    T_EQ(S_CargoCapacity(footman), 4);
    T_ASSERT(G_ActorRemoveSkill(footman, MAKEFOURCC('A', 'c', 'a', 'r')));
    T_EQ(S_CargoCapacity(footman), 8);
    T_ASSERT(G_ActorRemoveSkill(footman, MAKEFOURCC('A', 'm', 't', 'c')));
    T_EQ(S_CargoCapacity(footman), 0);
    footman->data.UnitAbilities = saved_abils;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
