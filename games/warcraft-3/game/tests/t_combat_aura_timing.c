#ifdef BZ_TESTS
#include "t_utils.h"

#define CAT_DEVOTION MAKEFOURCC('A', 'H', 'a', 'd')
#define CAT_JANGGO MAKEFOURCC('A', 'I', 'a', 'e')

typedef struct {
    edict_t *source;
    edict_t *recipient;
} catPair_t;

static char const cat_rows[] =
    "ID;PWXL;N;EBB;Y3;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Area1\"\n"
    "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"Area2\"\nC;Y1;X8;K\"DataA2\"\nC;Y1;X9;K\"BuffID2\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K2\nC;Y2;X4;K900\nC;Y2;X5;K1.5\nC;Y2;X6;K\"BHad\"\n"
    "C;Y2;X7;K900\nC;Y2;X8;K3\nC;Y2;X9;K\"BHad\"\n"
    "C;Y3;X1;K\"AIae\"\nC;Y3;X2;K\"AOae\"\nC;Y3;X3;K1\nC;Y3;X4;K900\nC;Y3;X5;K0.1\nC;Y3;X6;K\"BOae\"\nE\n";

static catPair_t cat_pair(float x) {
    edict_t *source = alloc_test_unit(MAKEFOURCC('H', 'p', 'a', 'l'), x, 0.0f);
    source->svflags |= SVF_MONSTER;
    source->data.UnitAbilities = NULL;
    return MAKE(catPair_t, .source = source,
                .recipient = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x + 100.0f, 0.0f));
}

static void cat_grant(edict_t *source, uint32_t ability, uint32_t rank) {
    source->unit_state->ranks[0] = MAKE(heroability_t, .code = ability, .level = rank);
    S_AuraProviderOwnershipChanged(source);
}

static void cat_time(uint32_t time) {
    level.framenum++;
    level.time = time;
}

static void cat_devotion(edict_t *recipient, float bonus) {
    T_FEQ(S_DevotionArmorBonus(recipient), bonus, 0.001f);
    T_EQ(S_UnitHasAuraBuff(recipient, MAKEFOURCC('B', 'H', 'a', 'd')), bonus > 0.0f);
}

static void cat_janggo(edict_t *recipient, bool active) {
    T_FEQ(S_EnduranceMoveBonus(recipient), active ? 0.1f : 0.0f, 0.001f);
    T_EQ(S_UnitHasAuraBuff(recipient, MAKEFOURCC('B', 'O', 'a', 'e')), active);
}

TEST(wc3_combat_aura_timing, acquisition_contact_and_periodic_refresh_are_distinct) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(cat_rows);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    catPair_t devotion = cat_pair(0.0f);
    catPair_t janggo = cat_pair(4000.0f);
    janggo.recipient->s.origin2.x = 5200.0f;
    cat_time(1000);
    cat_grant(devotion.source, CAT_DEVOTION, 1);
    cat_grant(janggo.source, CAT_JANGGO, 1);
    cat_devotion(devotion.recipient, 0.0f);
    cat_time(1600);
    cat_devotion(devotion.recipient, 1.5f);
    cat_janggo(janggo.recipient, false);
    cat_time(1700);
    cat_grant(devotion.source, CAT_DEVOTION, 2);
    janggo.recipient->s.origin2.x = 4100.0f;
    cat_devotion(devotion.recipient, 1.5f);
    cat_janggo(janggo.recipient, false);
    cat_time(2100);
    cat_janggo(janggo.recipient, true);
    janggo.recipient->s.origin2.x = 5200.0f;
    cat_time(3100);
    cat_devotion(devotion.recipient, 3.0f);
    cat_janggo(janggo.recipient, true);
    G_FreeEdict(devotion.source);
    cat_time(6100);
    cat_devotion(devotion.recipient, 3.0f);
    cat_janggo(janggo.recipient, false);
    cat_time(7100);
    cat_devotion(devotion.recipient, 0.0f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_combat_aura_timing, save_preserves_first_application_and_recipient_expiry) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(cat_rows);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    catPair_t devotion = cat_pair(0.0f);
    catPair_t janggo = cat_pair(4000.0f);
    uint32_t const source = devotion.source->s.number;
    uint32_t const recipient = devotion.recipient->s.number;
    uint32_t const carrier = janggo.source->s.number;
    uint32_t const walker = janggo.recipient->s.number;
    cstring_t file = Test_TempPath("combat-aura-timing.sav");
    cat_time(1000);
    cat_grant(devotion.source, CAT_DEVOTION, 1);
    cat_grant(janggo.source, CAT_JANGGO, 1);
    cat_time(1200);
    cat_devotion(devotion.recipient, 0.0f);
    cat_janggo(janggo.recipient, false);
    T_ASSERT(WriteGame(file));
    G_FreeEdict(devotion.source);
    G_FreeEdict(janggo.source);
    T_ASSERT(ReadGame(file));
    cat_time(1400);
    cat_devotion(g_edicts + recipient, 0.0f);
    cat_janggo(g_edicts + walker, false);
    cat_time(1600);
    cat_devotion(g_edicts + recipient, 1.5f);
    cat_janggo(g_edicts + walker, true);
    cat_time(1800);
    G_FreeEdict(g_edicts + source);
    g_edicts[walker].s.origin2.x = g_edicts[carrier].s.origin2.x + 1200.0f;
    T_ASSERT(WriteGame(file));
    cat_time(5600);
    cat_devotion(g_edicts + recipient, 0.0f);
    cat_janggo(g_edicts + walker, false);
    T_ASSERT(ReadGame(file));
    cat_time(5500);
    cat_devotion(g_edicts + recipient, 1.5f);
    cat_janggo(g_edicts + walker, true);
    cat_time(5600);
    cat_devotion(g_edicts + recipient, 0.0f);
    cat_janggo(g_edicts + walker, false);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
