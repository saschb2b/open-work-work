#ifdef BZ_TESTS
/*
 * A Peon whose building finishes goes back to gold (#1705). In 1.29.2 (tools/parity/probes/econ-build-return.j) a
 * Peon that had no order before building a Burrow 1341 from its mine came out of the finished Burrow with the current
 * order harvest and walked the 1162 to the mine; Peasants whose Farms finished 450 from the mine stood idle. Open Work
 * Work stood the Peon idle beside its Burrow.
 */
#include "t_utils.h"

#define BRM_CELLS 64 // pathing cells per side of the open test map, 2048 world units
#define BRM_MINE_X -600.0f // world x of the mine centre; the Burrow goes up 1100 east of it, as far as retail's
#define BRM_BUILD_S 5 // seconds; the Burrow's build time here, so a short run of frames finishes it

static char const brm_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\n"
    "C;Y1;X2;K\"code\"\n"
    "C;Y1;X3;K\"Data11\"\n"
    "C;Y1;X4;K\"Data12\"\n"
    "C;Y1;X5;K\"Data13\"\n"
    "C;Y2;X1;K\"Agld\"\n"
    "C;Y2;X2;K\"Agld\"\n"
    "C;Y2;X3;K12500\n"
    "C;Y2;X4;K1\n"
    "C;Y2;X5;K1\n"
    "C;Y3;X1;K\"Ahar\"\n"
    "C;Y3;X2;K\"Ahar\"\n"
    "C;Y3;X3;K10\n"
    "C;Y3;X4;K10\n"
    "C;Y3;X5;K10\n"
    "E\n";

static uint8_t brm_pathmap[BRM_CELLS * BRM_CELLS];

static edict_t *brm_unit(uint32_t class_id, float x, float collision, cstring_t abilities) {
    static UnitAbilities_t abil[4];
    static uint32_t next;
    edict_t *ent = alloc_test_unit(class_id, x, 0);
    UnitAbilities_t *ab = &abil[next++ % 4];
    ab->abilList = abilities;
    ent->data.UnitAbilities = ab, ent->collision = collision, ent->s.player = 0;
    ent->health.value = ent->health.max_value = 1000.0f;
    return ent;
}

/* An open world with a Gold Mine; a Peon with `abilities` puts up a Burrow 1100 east of it and works it to the end. */
static edict_t *brm_build(cstring_t abilities, edict_t **mine) {
    static UnitBalance_t balance;
    edict_t *peon, *burrow;
    reset_entities(); setup_test_world(); level.time = 0;
    memset(brm_pathmap, 0, sizeof(brm_pathmap));
    CM_SetupTestPathmap(BRM_CELLS, BRM_CELLS, brm_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024.0f, -1024.0f}, .max = {1024.0f, 1024.0f}));
    *mine = brm_unit(MAKEFOURCC('n','g','o','l'), BRM_MINE_X, 64.0f, "Agld");
    (*mine)->resources = 12500, (*mine)->s.player = PLAYER_NEUTRAL_PASSIVE, (*mine)->movetype = MOVETYPE_NONE;
    (*mine)->s.model = 1;
    gi.LinkEntity(*mine);
    peon = brm_unit(MAKEFOURCC('o','p','e','o'), BRM_MINE_X + 1000.0f, 16.0f, abilities);
    peon->movetype = MOVETYPE_STEP, peon->unitinfo.MoveSpeed = 190.0f;
    peon->stand = unit_stand, peon->die = unit_die, peon->think = monster_think;
    gi.LinkEntity(peon);
    unit_stand(peon);
    burrow = brm_unit(MAKEFOURCC('o','t','r','b'), BRM_MINE_X + 1100.0f, 64.0f, "");
    balance = *burrow->data.UnitBalance, balance.buildTime = BRM_BUILD_S;
    burrow->data.UnitBalance = &balance, burrow->movetype = MOVETYPE_NONE, burrow->s.model = 1;
    gi.LinkEntity(burrow);
    T_ASSERT(G_StartOrcConstruction(peon, burrow));
    T_ASSERT(peon->s.renderfx & RF_HIDDEN);
    FOR_LOOP(frame, (BRM_BUILD_S + 1) * 1000 / FRAMETIME) G_RunConstructionFrame(burrow);
    T_NULL(G_GetConstruction(burrow));
    return peon;
}

TEST(wc3_builder_returns_to_mine, a_peon_leaves_its_finished_burrow_for_the_mine) {
    slkTestData_t *rows = parse_slk_string(brm_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *peon = brm_build("Ahar", &mine);
    T_ASSERT(!(peon->s.renderfx & RF_HIDDEN));
    T_EQ(G_ScriptCurrentOrderId(peon), G_OrderId("harvest"));
    T_ASSERT(peon->goalentity == mine);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A builder that cannot mine has nothing to go back to and stands, as before. */
TEST(wc3_builder_returns_to_mine, a_builder_without_harvest_stands) {
    slkTestData_t *rows = parse_slk_string(brm_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *peon = brm_build("", &mine);
    T_ASSERT(!(peon->s.renderfx & RF_HIDDEN));
    T_EQ(G_ScriptCurrentOrderId(peon), 0);
    T_ASSERT(peon->goalentity != mine);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
