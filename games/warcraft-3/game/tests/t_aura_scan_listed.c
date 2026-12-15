/*
 * t_aura_scan_listed.c - a scan of the aura providers after the first (s_aura_scan.c) visits only the edicts that
 * can take part, and builds what a full walk of the edicts builds (#2166). Each unit spawned rescans (G_BindEntityData
 * calls S_AuraProviderOwnershipChanged), and on DotA 6.83c a full walk per creep over several thousand destructables
 * was about a quarter of a creep-wave tick. These pin the result the cheaper rescan must keep: the providers in edict
 * order, each one's active flag taken afresh, and the overlay and source-art bindings, after spawns, removals, a
 * reused slot and a provider turned inactive without an ownership change, at a frame's first scan too; and the full
 * walk where it still runs.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool S_TestAuraScanMatchesFull(void);
uint32_t S_TestAuraProviderCount(void);
uint32_t S_TestAuraScanVisits(void);
void S_TestUseAuraOwnershipCache(bool enabled);

#define ASL_FILLER 300 // edicts; scenery with no unit data, as a map's destructables, that only a full walk visits

/* Devotion Aura rank 3, 900 reach, 3 armor, buff Biml. */
static const char asl_slk[] =
    "ID;PWXL;N;EBB;Y2;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"Area3\"\nC;Y1;X5;K\"DataA3\"\nC;Y1;X6;K\"BuffID3\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K3\n"
    "C;Y2;X4;K900\nC;Y2;X5;K3\nC;Y2;X6;K\"Biml\"\nE\n";

/* A Paladin with Devotion Aura rank 3, reported as a provider change as a learned rank is. */
static edict_t *asl_paladin(float x) {
    edict_t *src = alloc_test_unit(MAKEFOURCC('H','p','a','l'), x, 0);
    src->health.value = src->health.max_value = 500;
    src->svflags |= SVF_MONSTER; src->movetype = MOVETYPE_NONE; src->s.player = 0;
    if (src->unit_state) src->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','a','d'), .level = 3);
    S_AuraProviderOwnershipChanged(src);
    return src;
}

static edict_t *asl_footman(float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->s.player = 0; unit->targtype = TARG_GROUND;
    return unit;
}

/* A Paladin among scenery and two Footmen with their recipient art, scanned in full in a new frame, with the
 * owned-ability cache in use as outside tests, so units owning no aura are carried over unvisited. */
static edict_t *asl_world(edict_t **foot1, edict_t **foot2) {
    edict_t *src;
    reset_entities(); setup_test_world();
    S_TestUseAuraOwnershipCache(true);
    src = asl_paladin(0);
    FOR_LOOP(i, ASL_FILLER) T_NOT_NULL(G_Spawn());
    *foot1 = asl_footman(40), *foot2 = asl_footman(80);
    level.time += 500 + FRAMETIME;
    level.framenum++;
    monster_think(*foot1); monster_think(*foot2);
    T_FEQ(S_DevotionArmorBonus(*foot1), 3.0f, 0.001f);
    return src;
}

/* Edicts the provider change's rescan visited. */
static uint32_t asl_rescan_visits(edict_t *changed) {
    uint32_t const before = S_TestAuraScanVisits();
    S_AuraProviderOwnershipChanged(changed);
    S_TestAuraProviderCount();
    return S_TestAuraScanVisits() - before;
}

TEST(wc3_aura_scan_listed, a_spawned_provider_rescans_only_the_units) {
    slkTestData_t *rows = parse_slk_string(asl_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *foot1, *foot2, *second;
    uint32_t visits;
    asl_world(&foot1, &foot2);
    T_EQ(S_TestAuraProviderCount(), 1);
    second = asl_paladin(120);
    visits = asl_rescan_visits(second);
    /* The two Paladins, the two Footmen and their art: none of the scenery. */
    T_ASSERT(visits > 0 && visits < 16);
    T_EQ(S_TestAuraProviderCount(), 2);
    T_ASSERT(S_TestAuraScanMatchesFull());
    S_TestUseAuraOwnershipCache(false);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_aura_scan_listed, removals_and_an_inactive_provider_match_a_full_walk) {
    slkTestData_t *rows = parse_slk_string(asl_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *foot1, *foot2, *src = asl_world(&foot1, &foot2), *late;
    /* Changes no ownership report names: the first Paladin hides, one Footman's art and the other Footman go. */
    src->s.renderfx |= RF_HIDDEN;
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == MAKEFOURCC('A','H','a','d') && ent->goalentity == foot1)
        G_FreeEdict(ent);
    G_FreeEdict(foot2);
    G_FreeEdict(g_edicts + src->s.number + 1); /* the first scenery edict */
    /* A second's wait frees the slots for reuse: the next unit lands among the scenery, below the old candidates. */
    level.time += 2000;
    late = asl_paladin(160);
    T_ASSERT(late->s.number < foot1->s.number);
    monster_think(foot1);
    T_ASSERT(asl_rescan_visits(late) < 16);
    T_EQ(S_TestAuraProviderCount(), 2);
    T_ASSERT(S_TestAuraScanMatchesFull());
    S_TestUseAuraOwnershipCache(false);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Edicts the next frame's first scan visited. */
static uint32_t asl_frame_visits(void) {
    uint32_t const before = S_TestAuraScanVisits();
    level.framenum++;
    S_TestAuraProviderCount();
    return S_TestAuraScanVisits() - before;
}

TEST(wc3_aura_scan_listed, a_new_frame_rescans_the_units_and_a_reset_or_a_flood_walks_every_edict) {
    slkTestData_t *rows = parse_slk_string(asl_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *foot1, *foot2, *src = asl_world(&foot1, &foot2);
    T_ASSERT(asl_frame_visits() < 16);
    T_EQ(S_TestAuraProviderCount(), 1);
    T_ASSERT(S_TestAuraScanMatchesFull());
    /* More spawns between two scans than the touched list holds. */
    FOR_LOOP(i, 1100) T_NOT_NULL(G_Spawn());
    T_ASSERT(asl_rescan_visits(src) > ASL_FILLER + 1100);
    T_ASSERT(S_TestAuraScanMatchesFull());
    /* A reset (a new map, a load's G_PoolsReset) leaves no list to trust. */
    G_ResetHeroPassiveCaches();
    T_ASSERT(asl_frame_visits() > ASL_FILLER + 1100);
    T_ASSERT(asl_frame_visits() < 16);
    S_TestUseAuraOwnershipCache(false);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#define ASL_CROWD 40 // Footmen owning no aura, which a scan carries over unvisited once it has seen them

TEST(wc3_aura_scan_listed, units_owning_no_aura_are_skipped_until_one_gains_an_aura) {
    slkTestData_t *rows = parse_slk_string(asl_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *foot1, *foot2, *crowd[ASL_CROWD];
    asl_world(&foot1, &foot2);
    FOR_LOOP(i, ASL_CROWD) crowd[i] = asl_footman(200 + 10 * (float)i);
    T_ASSERT(asl_frame_visits() > ASL_CROWD); /* each one seen once */
    T_ASSERT(asl_frame_visits() < 16);
    /* One learns Devotion Aura: its ownership report brings it back into the scan, as a provider. */
    crowd[7]->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','a','d'), .level = 3);
    T_ASSERT(asl_rescan_visits(crowd[7]) < 16);
    T_EQ(S_TestAuraProviderCount(), 2);
    T_ASSERT(S_TestAuraScanMatchesFull());
    T_ASSERT(asl_frame_visits() < 16);
    T_EQ(S_TestAuraProviderCount(), 2);
    /* Without the cache (the tests' default) a unit's auras are resolved afresh, so every unit is visited. */
    S_TestUseAuraOwnershipCache(false);
    S_TestAuraProviderCount();
    T_ASSERT(asl_frame_visits() > ASL_CROWD);
    T_ASSERT(S_TestAuraScanMatchesFull());
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
