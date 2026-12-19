#ifdef BZ_TESTS

/* Force of Nature with fewer trees than Treants (issue #1374). Retail 1.29.2 (hero probe, build/retail/heroprobe.py
 * nightelf): a Keeper of the Grove at rank 1 (2 Treants) ordered at the point of a lone tree cast it, EFFECT 0.85 s,
 * one Treant, the whole 125 mana and the cooldown. The engine refused any area with fewer trees than DataA.
 *
 * The creeps' version (ACfr) and a map's copy run the same class: 1.29.2 casts nothing without a target and takes the
 * point (tools/parity/probes/item-ability-units.j). ACfr went off at once here, without a tree, and refused the point
 * (found by the sweep of #2995). */

#include "test.h"
#include "../skills/s_skills.h"

#define FNT_FOREST MAKEFOURCC('A', 'E', 'f', 'n')
#define FNT_CREEP MAKEFOURCC('A', 'C', 'f', 'r')
#define FNT_COPY MAKEFOURCC('A', '0', 'f', 'n') // a map's own ability with code AEfn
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
    "ID;PWXL;N;E\nB;X9;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"Area1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"Cost1\"\nC;X8;K\"Cool1\"\nC;X9;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AEfn\"\nC;X2;K\"AEfn\"\nC;X3;K2\nC;X4;K150\nC;X5;K800\nC;X6;K60\nC;X7;K125\nC;X8;K20\nC;X9;K\"efon\"\n"
    "C;X1;Y3;K\"ACfr\"\nC;X2;K\"AEfn\"\nC;X3;K2\nC;X4;K150\nC;X5;K800\nC;X6;K60\nC;X7;K125\nC;X8;K20\nC;X9;K\"efon\"\n"
    "C;X1;Y4;K\"A0fn\"\nC;X2;K\"AEfn\"\nC;X3;K2\nC;X4;K150\nC;X5;K800\nC;X6;K60\nC;X7;K125\nC;X8;K20\nC;X9;K\"efon\"\n"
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

/* One tree in the area at rank 1: an order without a target does nothing. The cast at the tree goes through, makes one
 * Treant from it, spends the cost and starts the cooldown. */
static void fnt_cast_at_lone_tree(uint32_t code) {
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
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    tree = fnt_tree(FNT_TREE_X, 0);
    spell = S_AbilityItem(code);
    T_EQ(S_SpellTargetTypeForCode(spell.ability, code), SPELL_TARGET_POINT);
    T_ASSERT(!S_CastNoTargetSpell(caster, code));
    T_FEQ(caster->mana.value, FNT_MANA, 0.1f);
    target = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = tree->s.origin2);
    T_ASSERT(S_AbilityMessage(caster, A_VALIDATE, &MAKE(abilityCall_t, .item = &spell, .target = &target)));
    T_ASSERT(S_IssuePointTargetSpell(caster, code, &tree->s.origin2));
    FOR_LOOP(i, 20) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && unit->summon_ability == code && unit->class_id == FNT_TREANT) treants++;
    T_EQ(treants, 1u);
    T_ASSERT(G_GetDestructable(tree)->dead);
    T_FEQ(caster->mana.value, FNT_MANA - 125.0f, 1.0f);
    T_ASSERT(!S_SpellCooldownReady(caster, code));
    reset_entities();
    G_SetSLKRows("UnitBalance", old_bal), free_slk_rows(bal);
    G_SetSLKRows("UnitData", old_data), free_slk_rows(data);
    G_SetSLKRows("AbilityData", old_abil), free_slk_rows(abil);
}

/* The range query shares its field with the cast's target (abilityCall_t) and has no caster. The procedure read a
 * target from it: a script's order at a point further than the next step ended the game in item-ability-units.j. */
TEST(wc3_force_of_nature_trees, the_range_query_reads_no_target) {
    uint32_t const codes[] = { FNT_FOREST, FNT_CREEP };
    FOR_LOOP(i, 2) {
        abilityitem_t const item = S_AbilityItem(codes[i]);
        abilityCall_t call;
        memset(&call, 0xff, sizeof(call));
        call.item = &item; call.spell_approach_range = 800.0f;
        T_ASSERT(item.ability->proc(NULL, A_SPELL_APPROACH_RANGE, &call));
        T_FEQ(call.spell_approach_range, 800.0f, 0.1f);
    }
}

TEST(wc3_force_of_nature_trees, a_lone_tree_makes_one_treant) { fnt_cast_at_lone_tree(FNT_FOREST); }
TEST(wc3_force_of_nature_trees, the_creep_version_asks_for_the_trees) { fnt_cast_at_lone_tree(FNT_CREEP); }
TEST(wc3_force_of_nature_trees, a_map_copy_asks_for_the_trees) { fnt_cast_at_lone_tree(FNT_COPY); }

#endif
