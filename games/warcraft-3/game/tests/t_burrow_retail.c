#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const burrow_retail_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Area1\"\n"
    "C;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\nC;X8;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K250\n"
    "C;X5;K120\nC;X6;K4\nC;X7;K0\nC;X8;K\"\"\n"
    "C;X1;Y3;K\"Abtl\"\nC;X2;K\"Abtl\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K2000\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K1\nC;X8;K\"opeo\"\n"
    "C;X1;Y4;K\"Astd\"\nC;X2;K\"Astd\"\nC;X3;K\"\"\nC;X4;K0\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K\"\"\n"
    "E\n";

static char const burrow_weapons_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"unitWeapID\"\nC;X2;K\"weapsOn\"\nC;X3;K\"cool1\"\nC;X4;K\"dmgplus1\"\n"
    "C;X5;K\"dice1\"\nC;X6;K\"sides1\"\nC;X7;K\"atkType1\"\nC;X8;K\"weapTp1\"\n"
    "C;X1;Y2;K\"otrb\"\nC;X2;K1\nC;X3;K4\nC;X4;K22\n"
    "C;X5;K1\nC;X6;K5\nC;X7;K\"pierce\"\nC;X8;K\"missile\"\n"
    "E\n";

static umove_t burrow_test_busy_move = { "walk", NULL, NULL, CAbilityMove };

TEST(wc3_burrow_retail, cooldown_scales_as_authored_div_one_plus_peons) {
    slkTestData_t *ab_rows = parse_slk_string(burrow_retail_slk);
    slkTestData_t *wp_rows = parse_slk_string(burrow_weapons_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_wp = G_SetSLKRows("UnitWeapons", wp_rows);
    static UnitAbilities_t const burrow_ab = { .abilList = "Abun,Abtl,Astd" };
    edict_t *burrow, *peons[4];

    reset_entities(); setup_test_world();
    burrow = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 0, 0);
    burrow->data.UnitAbilities = &burrow_ab;
    burrow->s.player = 0;
    burrow->stand = unit_stand;
    burrow->unit_state->attack1.cooldown = 4.0f;

    FOR_LOOP(i, 4) {
        peons[i] = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 32.0f, 0);
        peons[i]->s.player = 0; peons[i]->targtype = TARG_GROUND; peons[i]->stand = unit_stand;
    }

    /* Retail 1.29.2 Orc Burrow (cool1=4.0): 1->2.0s, 2->1.333s, 3->1.0s, 4->0.8s. */
    T_ASSERT(S_CargoTryLoad(burrow, peons[0]));
    T_FEQ(burrow->unit_state->attack1.cooldown, 2.0f, 0.01f);
    T_ASSERT(S_CargoTryLoad(burrow, peons[1]));
    T_FEQ(burrow->unit_state->attack1.cooldown, 4.0f / 3.0f, 0.01f);
    T_ASSERT(S_CargoTryLoad(burrow, peons[2]));
    T_FEQ(burrow->unit_state->attack1.cooldown, 1.0f, 0.01f);
    T_ASSERT(S_CargoTryLoad(burrow, peons[3]));
    T_FEQ(burrow->unit_state->attack1.cooldown, 0.8f, 0.01f);

    /* Unloading all Peons must restore authored cooldown (4.0s). */
    S_CargoStandDown(burrow);
    T_FEQ(burrow->unit_state->attack1.cooldown, 4.0f, 0.01f);

    G_SetSLKRows("UnitWeapons", old_wp); free_slk_rows(wp_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}

TEST(wc3_burrow_retail, battle_stations_summons_busy_peons_and_multi_selected_burrows) {
    slkTestData_t *ab_rows = parse_slk_string(burrow_retail_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    static UnitAbilities_t const burrow_ab = { .abilList = "Abun,Abtl,Astd" };
    edict_t *clent = &g_edicts[0];
    edict_t *burrow1, *burrow2, *busy_peon1, *busy_peon2;

    reset_entities(); setup_test_world();
    burrow1 = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 0, 0);
    burrow2 = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 256, 0);
    burrow1->data.UnitAbilities = burrow2->data.UnitAbilities = &burrow_ab;
    burrow1->s.player = burrow2->s.player = clent->client->ps.number;
    burrow1->stand = burrow2->stand = unit_stand;
    burrow1->health.value = burrow1->health.max_value = 600.0f;
    burrow2->health.value = burrow2->health.max_value = 600.0f;
    burrow1->svflags |= SVF_MONSTER; burrow2->svflags |= SVF_MONSTER;

    /* Fill 3 of burrow1's 4 slots so burrow1 takes 1 Peon and burrow2 takes the other. */
    FOR_LOOP(i, 3) {
        edict_t *p = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0, 0);
        p->s.player = clent->client->ps.number; p->targtype = TARG_GROUND; p->stand = unit_stand;
        p->health.value = p->health.max_value = 250.0f; p->svflags |= SVF_MONSTER;
        T_ASSERT(S_CargoTryLoad(burrow1, p));
    }

    busy_peon1 = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 200, 0);
    busy_peon2 = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 600, 0);
    busy_peon1->s.player = busy_peon2->s.player = clent->client->ps.number;
    busy_peon1->targtype = busy_peon2->targtype = TARG_GROUND;
    busy_peon1->stand = busy_peon2->stand = unit_stand;
    busy_peon1->health.value = busy_peon1->health.max_value = 250.0f;
    busy_peon2->health.value = busy_peon2->health.max_value = 250.0f;
    busy_peon1->svflags |= SVF_MONSTER; busy_peon2->svflags |= SVF_MONSTER;
    busy_peon1->currentmove = &burrow_test_busy_move;
    busy_peon2->currentmove = &burrow_test_busy_move;

    /* Select both Burrows and invoke Battle Stations: busy Peons must answer (Abtl DataB1=1). */
    G_SelectEntity(clent->client, burrow1);
    G_SelectEntity(clent->client, burrow2);
    CAbilityBattlestations(clent, A_COMMAND, NULL);

    T_NOT_NULL(busy_peon1->currentmove);
    T_EQ(busy_peon1->currentmove->proc, CAbilityBattlestations);
    T_NOT_NULL(busy_peon2->currentmove);
    T_EQ(busy_peon2->currentmove->proc, CAbilityBattlestations);
    /* burrow1 (1 free slot) summons nearest Peon; burrow2 summons the second Peon. */
    T_EQ(busy_peon1->orders->resource_goal, burrow1);
    T_EQ(busy_peon2->orders->resource_goal, burrow2);

    /* Move Peons into range, load one into each Burrow, then Stand Down must unload BOTH selected Burrows. */
    busy_peon1->s.origin2 = burrow1->s.origin2;
    busy_peon2->s.origin2 = burrow2->s.origin2;
    T_ASSERT(S_CargoTryLoad(burrow1, busy_peon1));
    T_ASSERT(S_CargoTryLoad(burrow2, busy_peon2));
    CAbilityStandDown(clent, A_COMMAND, NULL);
    T_EQ(G_GetCargo(burrow1)->count, 0);
    T_EQ(G_GetCargo(burrow2)->count, 0);

    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}
#endif
