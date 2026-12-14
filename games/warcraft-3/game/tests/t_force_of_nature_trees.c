#ifdef BZ_TESTS

/* Force of Nature with fewer trees than Treants (issue #1374). Retail 1.29.2 (hero probe, build/retail/heroprobe.py
 * nightelf): a Keeper of the Grove at rank 1 (2 Treants) ordered at the point of a lone tree cast it, EFFECT 0.85 s,
 * one Treant, the whole 125 mana and the cooldown. The engine refused any area with fewer trees than DataA. */

#include "test.h"
#include "../skills/s_skills.h"

#define FNT_FOREST MAKEFOURCC('A', 'E', 'f', 'n')
#define FNT_TREANT MAKEFOURCC('e', 'f', 'o', 'n')
#define FNT_TREE_X 300.0f // world x; the lone tree, inside the 800 cast range
#define FNT_MANA 500.0f // mana; the caster's, above the cost

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* AEfn as 1.29.2's AbilityData has it at rank 1: 2 Treants (DataA), 150 area, 800 range, 60 s, 125 mana, 20 s
 * cooldown, efon. */
static char const fnt_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"Area1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"Cost1\"\nC;X8;K\"Cool1\"\nC;X9;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AEfn\"\nC;X2;K\"AEfn\"\nC;X3;K2\nC;X4;K150\nC;X5;K800\nC;X6;K60\nC;X7;K125\nC;X8;K20\nC;X9;K\"efon\"\n"
    "E\n";
static char const fnt_unit_data[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;X1;Y1;K\"unitID\"\nC;X2;K\"targType\"\nC;X3;K\"movetp\"\nC;X4;K\"collision\"\n"
    "C;X1;Y2;K\"efon\"\nC;X2;K\"ground\"\nC;X3;K\"foot\"\nC;X4;K16\n"
    "E\n";
static char const fnt_unit_balance[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"realHP\"\n"
    "C;X1;Y2;K\"efon\"\nC;X2;K300\n"
    "E\n";

static edict_t *fnt_tree(float x, float y) {
    edict_t *tree = G_Spawn();
    tree->class_id = tree->s.class_id = MAKEFOURCC('B','0','0','X');
    G_BindEntityData(tree);
    tree->s.origin = MAKE(vec3_t, x, y, 0), tree->s.origin2 = MAKE(vec2_t, x, y), tree->s.scale = 1.0f;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 200.0f;
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    G_GetDestructable(tree)->placement_solid = false;
    G_GetDestructable(tree)->pathing_active = false;
    return tree;
}

/* One tree in the area at rank 1: the cast goes through, makes one Treant from it, spends the cost and starts the
 * cooldown. */
TEST(wc3_force_of_nature_trees, a_lone_tree_makes_one_treant) {
    slkTestData_t *abil = parse_slk_string(fnt_abilities), *data = parse_slk_string(fnt_unit_data);
    slkTestData_t *bal = parse_slk_string(fnt_unit_balance), *old_abil, *old_data, *old_bal;
    edict_t *caster, *tree;
    uint32_t treants = 0;
    abilityitem_t spell;
    spellTarget_t target;

    reset_entities(); setup_test_world(); level.time = 1000;
    old_abil = G_SetSLKRows("AbilityData", abil), old_data = G_SetSLKRows("UnitData", data);
    old_bal = G_SetSLKRows("UnitBalance", bal);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    caster = alloc_test_unit(MAKEFOURCC('E','k','e','e'), 0, 0);
    caster->svflags |= SVF_MONSTER, caster->s.player = 0, caster->stand = unit_stand;
    caster->health.value = caster->health.max_value = 500.0f;
    caster->mana.value = caster->mana.max_value = FNT_MANA;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = FNT_FOREST, .level = 1);
    tree = fnt_tree(FNT_TREE_X, 0);
    spell = S_AbilityItem(FNT_FOREST);
    target = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = tree->s.origin2);
    T_ASSERT(S_AbilityMessage(caster, A_VALIDATE, &MAKE(abilityCall_t, .item = &spell, .target = &target)));
    T_ASSERT(S_IssuePointTargetSpell(caster, FNT_FOREST, &tree->s.origin2));
    FOR_LOOP(i, 20) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && unit->summon_ability == FNT_FOREST && unit->class_id == FNT_TREANT) treants++;
    T_EQ(treants, 1u);
    T_ASSERT(G_GetDestructable(tree)->dead);
    T_FEQ(caster->mana.value, FNT_MANA - 125.0f, 1.0f);
    T_ASSERT(!S_SpellCooldownReady(caster, FNT_FOREST));
    reset_entities();
    G_SetSLKRows("UnitBalance", old_bal), free_slk_rows(bal);
    G_SetSLKRows("UnitData", old_data), free_slk_rows(data);
    G_SetSLKRows("AbilityData", old_abil), free_slk_rows(abil);
}

#endif
