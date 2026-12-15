#ifdef BZ_TESTS
#include "t_utils.h"

#define EARTHQUAKE_CODE MAKEFOURCC('A', 'O', 'e', 'q')
#define EARTHQUAKE_SLOW MAKEFOURCC('B', 'O', 'e', 'q')
#define EARTHQUAKE_STRUCTURE_BUFF MAKEFOURCC('B', '0', 'e', 'q')

/* A custom second BuffID makes it possible to distinguish the authored token from a fixed BOea. */
static char const earthquake_structure_slk[] =
    "ID;PWXL;N;EBB;Y2;X14\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
    "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\n"
    "C;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"DataC1\"\nC;Y1;X12;K\"Area1\"\n"
    "C;Y1;X13;K\"BuffID1\"\nC;Y1;X14;K\"levels\"\n"
    "C;Y2;X1;K\"AOeq\"\nC;Y2;X2;K\"AOeq\"\nC;Y2;X3;K\"ground,structure,debris,tree\"\n"
    "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"1000\"\n"
    "C;Y2;X7;K\"5\"\nC;Y2;X8;K\"5\"\nC;Y2;X9;K\"0.5\"\n"
    "C;Y2;X10;K\"50\"\nC;Y2;X11;K\"0.75\"\nC;Y2;X12;K\"250\"\n"
    "C;Y2;X13;K\"BOeq,B0eq\"\nC;Y2;X14;K\"1\"\nE\n";

static edict_t *quake_target(uint32_t type, uint32_t player, float x, bool structure) {
    edict_t *u = alloc_test_unit(type, x, 0.0f);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->targtype = structure ? TARG_STRUCTURE : TARG_GROUND;
    if (structure) u->s.flags |= EF_BUILDING;
    u->collision = 60.0f;
    u->health.value = u->health.max_value = 500.0f;
    return u;
}

TEST(wc3_earthquake_structure_buff, applies_second_buff_on_structure_pulses_for_one_second) {
    static UnitAbilities_t const abilities = { .abilList = "AOeq" };
    uint32_t const tower = MAKEFOURCC('h', 'w', 't', 'w');
    vec2_t const center = { 0.0f, 0.0f };
    slkTestData_t *rows = parse_slk_string(earthquake_structure_slk), *old;
    edict_t *thinker = NULL;

    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = quake_target(MAKEFOURCC('O', 'f', 'a', 'r'), 0, -350.0f, false);
    edict_t *edge = quake_target(tower, 1, 300.0f, true);
    edict_t *outside = quake_target(tower, 1, 450.0f, true);
    edict_t *friendly = quake_target(tower, 0, -150.0f, true);
    edict_t *footman = quake_target(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 80.0f, false);
    caster->data.UnitAbilities = &abilities;
    caster->mana.value = caster->mana.max_value = 500.0f;

    T_ASSERT(S_CastPointTargetSpell(caster, EARTHQUAKE_CODE, &center));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == caster) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    if (thinker) {
        level.time = 1499; earthquake_think(thinker);
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_STRUCTURE_BUFF), 0u);
        T_FEQ(edge->health.value, 500.0f, 0.001f);

        level.time++; earthquake_think(thinker);
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_STRUCTURE_BUFF), 1u);
        T_EQ(G_UnitStatusLevel(friendly, EARTHQUAKE_STRUCTURE_BUFF), 1u);
        T_EQ(G_UnitStatusLevel(outside, EARTHQUAKE_STRUCTURE_BUFF), 0u);
        T_EQ(G_UnitStatusLevel(footman, EARTHQUAKE_STRUCTURE_BUFF), 0u);
        T_EQ(G_UnitStatusLevel(footman, EARTHQUAKE_SLOW), 1u);
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_SLOW), 0u);
        T_FEQ(edge->health.value, 450.0f, 0.001f);
#ifdef WC3_EARTHQUAKE_FRIENDLY_FIRE
        T_FEQ(friendly->health.value, 450.0f, 0.001f);
#else
        T_FEQ(friendly->health.value, 500.0f, 0.001f);
#endif
        T_FEQ(outside->health.value, 500.0f, 0.001f);

        level.time = 2499;
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_STRUCTURE_BUFF), 1u);
        level.time++;
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_STRUCTURE_BUFF), 0u);
        earthquake_think(thinker);
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_STRUCTURE_BUFF), 1u);
        T_FEQ(edge->health.value, 400.0f, 0.001f);

        S_SpellCancelChannel(caster);
        level.time = 3499;
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_STRUCTURE_BUFF), 1u);
        level.time++;
        T_EQ(G_UnitStatusLevel(edge, EARTHQUAKE_STRUCTURE_BUFF), 0u);
        T_EQ(G_UnitStatusLevel(footman, EARTHQUAKE_SLOW), 1u);
        T_FEQ(edge->health.value, 400.0f, 0.001f);
    }
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
