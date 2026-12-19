/*
 * t_aura_buff_level.c -- a unit inside a Hero aura carries the aura's buff for scripts (#1840). 1.29.2 measured with
 * the hero-effect kit (tools/parity/probes/hero-effects-passive.j): GetUnitAbilityLevel(u, 'BHad') is 1 for an own
 * Footman, the Hero and a summon beside a Paladin with Devotion Aura, and UnitHasBuffBJ is true beside a Paladin
 * with the aura learned (item-aura-linger.j). Ours applies auras from a cache without a status, so every aura buff
 * read 0, though the info panel shows the buff icon.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Devotion Aura level 1 with a non-stock armor bonus; its BuffID is the stock BHad. */
static char const abl_abilities[] =
    "ID;PWXL;N;EBB;Y2;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"targs1\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K900\nC;Y2;X4;K2.5\nC;Y2;X5;K1\nC;Y2;X6;K\"BHad\"\n"
    "C;Y2;X7;K\"air,ground,friend,self,vuln,invu\"\nE\n";

static edict_t *abl_find(uint32_t class_id, float x) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (ent->inuse && ent->class_id == class_id && fabsf(ent->s.origin2.x - x) < 100.0f) return ent;
    }
    return NULL;
}

TEST(wc3_aura_buff_level, a_unit_in_devotion_aura_has_its_buff) {
    static UnitAbilities_t devotion = { .abilList = "AHad", .heroAbilList = "" };
    slkTestData_t *rows = parse_slk_string(abl_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *paladin, *near, *far;

    setup_test_world();
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-4096, -4096}, .max = {4096, 4096})); /* room for the far unit */
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit abl_paladin = null\n"
        "  unit abl_near = null\n"
        "  unit abl_far = null\n"
        "endglobals\n"
        "function ABL_Check takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAbilityLevel(abl_near, 'BHad') == 1, \"the Footman in the aura has BHad\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(abl_near, 'BHad') > 0, \"UnitHasBuffBJ's test sees it\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(abl_paladin, 'BHad') == 1, \"the Paladin has his own aura's buff\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(abl_far, 'BHad') == 0, \"a Footman out of range has none\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set abl_paladin = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  set abl_near = CreateUnit(Player(0), 'hfoo', 200.0, 0.0, 0.0)\n"
        "  set abl_far = CreateUnit(Player(0), 'hfoo', 3000.0, 0.0, 0.0)\n"
        "endfunction\n"));
    paladin = abl_find(MAKEFOURCC('H', 'p', 'a', 'l'), 0.0f);
    near = abl_find(MAKEFOURCC('h', 'f', 'o', 'o'), 200.0f);
    far = abl_find(MAKEFOURCC('h', 'f', 'o', 'o'), 3000.0f);
    T_NOT_NULL(paladin);
    T_NOT_NULL(near);
    T_NOT_NULL(far);
    if (paladin && near && far) {
        paladin->data.UnitAbilities = &devotion;
        /* The fixture's unit rows have no target type; Devotion Aura reaches ground units. */
        paladin->targtype = near->targtype = far->targtype = TARG_GROUND;
        S_AuraProviderOwnershipChanged(paladin);
        level.time += 500 + FRAMETIME;
        FOR_LOOP(i, 3) S_UpdateHeroAuraEffects((edict_t *[]){ paladin, near, far }[i]);
        T_EQ(S_DevotionAuraBuff(near), MAKEFOURCC('B', 'H', 'a', 'd'));
        jass_callbyname(level.vm, "ABL_Check", true);
        jass_runevents(level.vm);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Spiked Carapace (stock AUts, BuffID BUts): 1.29.2 puts its buff on the Crypt Lord who has it. */
static char const abl_spiked[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataC1\"\nC;Y1;X4;K\"levels\"\nC;Y1;X5;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AUts\"\nC;Y2;X2;K\"AUts\"\nC;Y2;X3;K5\nC;Y2;X4;K1\nC;Y2;X5;K\"BUts\"\nE\n";

TEST(wc3_aura_buff_level, spiked_carapace_buffs_its_owner) {
    static UnitAbilities_t spiked = { .abilList = "AUts", .heroAbilList = "" };
    slkTestData_t *rows = parse_slk_string(abl_spiked), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *lord;

    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit abl_lord = null\n"
        "endglobals\n"
        "function ABL_Spiked takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAbilityLevel(abl_lord, 'BUts') == 1, \"the Crypt Lord has BUts\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(abl_lord, 'BHad') == 0, \"and no other aura's buff\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set abl_lord = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "endfunction\n"));
    lord = abl_find(MAKEFOURCC('H', 'p', 'a', 'l'), 0.0f);
    T_NOT_NULL(lord);
    if (lord) {
        lord->data.UnitAbilities = &spiked;
        S_AuraProviderOwnershipChanged(lord);
        jass_callbyname(level.vm, "ABL_Spiked", true);
        jass_runevents(level.vm);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
