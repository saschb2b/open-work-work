#ifdef BZ_TESTS
/* Hardened Skin's floor replaces only a hit its reduction eats whole, and script attack damage keeps what it left
 * below 1, as in 1.29.2 (#2186). tools/parity/probes/hardened-skin-floor.j (attack damage, Chaos, armor 0, Assk: 12
 * off, at least 3): 1, 2, 4 and 12 left 3; 12.5 left 0.5, 13 left 1, 14.9 left 2.9, 20 left 8. Ours floored with MAX
 * (13 -> 3) and lifted 0.5 to the 1-point floor of G_ScriptDamageAmount. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

/* A certain creep Hardened Skin with a non-stock floor of 5 (Ansk: DataA1 chance, DataB1 floor, DataC1 reduction). */
static char const hsko_slk[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y2;X1;K\"Ansk\"\nC;Y2;X2;K\"Ansk\"\nC;Y2;X3;K\"100\"\nC;Y2;X4;K\"5\"\nC;Y2;X5;K\"12\"\nE\n";

static UnitAbilities_t hsko_abils = { .abilList = "Ansk" };

TEST(wc3_hardened_skin_order, the_floor_replaces_only_a_hit_the_reduction_eats) {
    slkTestData_t *rows = parse_slk_string(hsko_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *t;
    reset_entities(); setup_test_world();
    t = alloc_test_unit(MAKEFOURCC('n','o','g','r'), 320.0f, 256.0f);
    t->data.UnitAbilities = &hsko_abils;
    T_FEQ(S_HardenedSkinDamage(t, 1.0f), 5.0f, 0.001f);
    T_FEQ(S_HardenedSkinDamage(t, 12.0f), 5.0f, 0.001f);
    T_FEQ(S_HardenedSkinDamage(t, 12.5f), 0.5f, 0.001f);
    T_FEQ(S_HardenedSkinDamage(t, 13.0f), 1.0f, 0.001f);
    T_FEQ(S_HardenedSkinDamage(t, 16.9f), 4.9f, 0.001f);
    T_FEQ(S_HardenedSkinDamage(t, 40.0f), 28.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Script attack damage: what Hardened Skin leaves below 1 stays, the 1-point floor of G_ScriptDamageAmount does not
 * lift it (1.29.2: 0.5 of a 12.5-point Chaos attack). */
TEST(wc3_hardened_skin_order, a_script_attack_keeps_a_remainder_below_one) {
    slkTestData_t *rows = parse_slk_string(hsko_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *t;
    reset_entities(); setup_test_world();
    t = alloc_test_unit(MAKEFOURCC('n','o','g','r'), 320.0f, 256.0f);
    t->data.UnitAbilities = &hsko_abils;
    t->unit_state->armor_value = 0.0f;
    T_FEQ(G_ScriptDamageAmount(t, &MAKE(scriptDamage_t, .amount = 12.5f, .attack = true, .atk = 5 /* CHAOS */, .dtype = 4 /* NORMAL */)), 0.5f, 0.001f);
    T_FEQ(G_ScriptDamageAmount(t, &MAKE(scriptDamage_t, .amount = 12.5f, .attack = false, .atk = 5 /* CHAOS */, .dtype = 4 /* NORMAL */)), 12.5f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
