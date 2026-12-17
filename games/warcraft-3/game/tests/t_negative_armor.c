#ifdef BZ_TESTS
/* Negative armor counts in whole points toward zero and stops at -20, as in 1.29.2 (#1669,
 * tools/parity/probes/combat-damage-table.j): 100 ATTACK_TYPE_MELEE DAMAGE_TYPE_NORMAL on a Footman whose armor
 * BlzSetUnitArmor set took 111.641 at -2.5 (2 - 0.94^2) and 170.989 at -30 (2 - 0.94^20, as at -20). Ours used the raw
 * value: 114 and 184. Positive armor keeps its fraction (0.5: 97.088 on both). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);

/* What 100 MELEE NORMAL takes from a Large unit (Normal against Large is 1.0) with `armor`. */
static float narm_lost(edict_t *unit, float armor) {
    scriptDamage_t const dmg = { .amount = 100.0f, .atk = 1 /* ATTACK_TYPE_MELEE */, .dtype = 4 /* NORMAL */ };
    unit->unit_state->armor_value = armor;
    return G_ScriptDamageAmount(unit, &dmg);
}

TEST(wc3_negative_armor, counts_whole_points_toward_zero_and_stops_at_twenty) {
    bool const loaded = game.constants.combatConstantsLoaded;
    edict_t *u;
    reset_entities(); setup_test_world();
    game.constants.combatConstantsLoaded = false; /* stock DefenseArmor 0.06 */
    u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    u->unit_state->defense_type = 2;
    T_FEQ(narm_lost(u, -1.0f), 106.000f, 0.01f);
    T_FEQ(narm_lost(u, -2.5f), 111.641f, 0.01f);
    T_FEQ(narm_lost(u, -4.0f), 121.926f, 0.01f);
    T_FEQ(narm_lost(u, -10.0f), 146.139f, 0.01f);
    T_FEQ(narm_lost(u, -20.0f), 170.989f, 0.01f);
    T_FEQ(narm_lost(u, -30.0f), 170.989f, 0.01f);
    T_FEQ(narm_lost(u, -0.5f), 100.000f, 0.001f); /* toward zero: no whole point */
    T_FEQ(narm_lost(u, 0.5f), 97.088f, 0.01f);   /* positive armor keeps its fraction */
    game.constants.combatConstantsLoaded = loaded;
}

/* The same firing range with DefenseArmor=0.10 changed positive armor alone in 1.29.2. */
TEST(wc3_negative_armor, the_map_factor_applies_only_to_positive_armor) {
    bool const loaded = game.constants.combatConstantsLoaded;
    float const factor = game.constants.defenseArmor;
    game.constants.combatConstantsLoaded = true;
    game.constants.defenseArmor = 0.1f;
    T_FEQ(S_ArmorDamageFactor(4) * 100, 71.42857f, 0.0001f);
    T_FEQ(S_ArmorDamageFactor(-4) * 100, 121.925f, 0.0001f);
    T_FEQ(S_ArmorDamageFactor(-5) * 105, 132.94f, 0.01f);
    T_FEQ(S_ArmorDamageFactor(-12) * 100, 152.407f, 0.0001f);
    game.constants.defenseArmor = factor;
    game.constants.combatConstantsLoaded = loaded;
}
#endif
