#ifdef BZ_TESTS

#include "t_utils.h"
#include "t_channel_clock.h"

#define STARFALL_BUILDING_CODE MAKEFOURCC('A', 'E', 's', 'f')

static char const starfall_building_rows[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\n"
    "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\n"
    "C;Y1;X11;K\"Cost1\"\nC;Y1;X12;K\"Cool1\"\n"
    "C;Y2;X1;K\"AEsf\"\nC;Y2;X2;K\"AEsf\"\nC;Y2;X3;K1\n"
    "C;Y2;X4;K\"air,ground,enemy,structure\"\nC;Y2;X5;K45\nC;Y2;X6;K30\n"
    "C;Y2;X7;K1000\nC;Y2;X8;K50\nC;Y2;X9;K1.5\nC;Y2;X10;K0.35\n"
    "C;Y2;X11;K200\nC;Y2;X12;K180\nE\n";
static UnitAbilities_t const starfall_building_caster = { .abilList = "AEsf" };
static UnitAbilities_t const starfall_building_immune = { .abilList = "ACmi" };

static edict_t *starfall_building_unit(uint32_t code, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(code, x, 0);
    unit->s.player = player;
    unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 2000.0f;
    return unit;
}

TEST(wc3_starfall_building_damage, retains_fractional_damage_on_structures_when_cast_or_stopped) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(starfall_building_rows);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = starfall_building_unit(MAKEFOURCC('E', 'm', 'o', 'o'), 0, 0);
    edict_t *tower = starfall_building_unit(MAKEFOURCC('h', 'w', 't', 'w'), 200, 1);
    edict_t *foot = starfall_building_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 300, 1);
    edict_t *immune = starfall_building_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 400, 1);
    edict_t *mage = starfall_building_unit(MAKEFOURCC('H', 'a', 'm', 'g'), 500, 1);
    edict_t *outside = starfall_building_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1100, 1);
    caster->mana.value = caster->mana.max_value = 500.0f;
    caster->data.UnitAbilities = &starfall_building_caster;
    tower->targtype = TARG_STRUCTURE;
    tower->s.flags |= EF_BUILDING;
    immune->data.UnitAbilities = &starfall_building_immune;
    mage->unit_state->defense_type = 5; /* Hero armor. */

    T_ASSERT(S_UnitSpellImmune(immune));
    G_SeedRandom(1292);
    T_ASSERT(S_CastNoTargetSpell(caster, STARFALL_BUILDING_CODE));
    T_FEQ(caster->mana.value, 300.0f, 0.001f);
    T_FEQ(S_SpellCooldownRemaining(caster, STARFALL_BUILDING_CODE), 180.0f, 0.001f);
    T_FEQ(tower->health.value, 2000.0f, .001f);
    channel_test_ticks(30);
    T_FEQ(tower->health.value, 1982.5f, 0.001f);
    T_FEQ(foot->health.value, 1950.0f, 0.001f);
    T_FEQ(immune->health.value, 1950.0f, 0.001f);
    T_FEQ(mage->health.value, 1965.0f, 0.001f);
    T_FEQ(outside->health.value, 2000.0f, 0.001f);

    channel_test_ticks(10);
    T_FEQ(tower->health.value, 1965.0f, 0.001f);
    S_SpellCancelChannel(caster);
    channel_test_ticks(30);
    G_RunEntities();
    T_FEQ(tower->health.value, 1965.0f, 0.001f);
    T_FEQ(S_SpellCooldownRemaining(caster, STARFALL_BUILDING_CODE), 173.0f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
