#ifdef BZ_TESTS
#include "t_utils.h"

static char const dpr_rows[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X5;K\"Area1\"\nC;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"BuffID1\"\n"
    "C;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\n"
    "C;Y2;X1;K\"AItb\"\nC;X2;K\"AItb\"\nC;X3;K1\nC;X4;K\"air,ground,ward,enemy,neutral,vuln,invu\"\n"
    "C;X5;K1000\nC;X6;K20\nC;X7;K20\nC;X8;K3\nC;X9;K\"Bdet\"\n"
    "C;Y3;X1;K\"AIda\"\nC;X2;K\"AIda\"\nC;X3;K1\nC;X4;K\"ground,air,friend,self,invu,vuln\"\n"
    "C;X5;K600\nC;X6;K30\nC;X7;K30\nC;X8;K2\nC;X9;K\"Bdef\"\n"
    "C;Y4;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X8;K6\nC;X10;K1\nC;X11;K1\nE\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster; } dprFixture_t;

static edict_t *dpr_unit(float distance, float collision, uint32_t owner) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), distance, 0);
    unit->s.player = owner;
    unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->collision = collision;
    unit->health.value = unit->health.max_value = 420;
    unit->unit_state->armor_value = 2;
    gi.LinkEntity(unit);
    return unit;
}

static dprFixture_t dpr_begin(void) {
    static UnitAbilities_t const pack = { .abilList = "AInv" };
    reset_entities();
    setup_test_world();
    level.time = 3000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    game.clients[0].ps.number = 0;
    game.clients[1].ps.number = 1;
    memset(level.alliances, 0, sizeof(level.alliances));
    dprFixture_t fix = { .rows = parse_slk_string(dpr_rows), .caster = dpr_unit(0, 32, 0) };
    fix.old = G_SetSLKRows("AbilityData", fix.rows);
    fix.caster->data.UnitAbilities = &pack;
    G_SelectEntity(&game.clients[0], fix.caster);
    return fix;
}

static void dpr_use(edict_t *caster, uint32_t item_id, ItemData_t const *data) {
    edict_t *item = alloc_test_unit(item_id, 0, 0);
    item->targtype = TARG_ITEM;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->inventory_slot = -1;
    T_ASSERT(G_AddItemToSlot(caster, item, 0));
    G_UseItem(caster, 0);
}

static void dpr_end(dprFixture_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

TEST(wc3_dust_protection_reach, dust_reveals_by_the_targets_own_collision) {
    static ItemData_t const dust = { .abilList = "AItb" };
    dprFixture_t fix = dpr_begin();
    edict_t *targets[] = {
        dpr_unit(980, 31, 1), dpr_unit(1030, 31, 1), dpr_unit(1040, 31, 1),
        dpr_unit(1010, 16, 1), dpr_unit(1020, 16, 1),
    };
    bool const reached[] = { true, true, false, true, false };
    FOR_LOOP(i, sizeof(targets) / sizeof(*targets)) {
        targets[i]->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
        T_ASSERT(S_UnitIsInvisibleToPlayer(targets[i], 0));
    }

    dpr_use(fix.caster, MAKEFOURCC('d','u','s','t'), &dust);
    FOR_LOOP(i, sizeof(targets) / sizeof(*targets)) {
        T_EQ(unit_findstatus(targets[i], MAKEFOURCC('B','d','e','t')) != NULL, reached[i]);
        T_EQ(S_UnitIsDetectedByPlayer(targets[i], 0), reached[i]);
        T_EQ(S_UnitIsInvisibleToPlayer(targets[i], 0), !reached[i]);
    }
    T_NULL(unit_findstatus(fix.caster, MAKEFOURCC('B','d','e','t')));
    level.time += 20000;
    T_ASSERT(S_UnitIsInvisibleToPlayer(targets[0], 0));
    dpr_end(&fix);
}

TEST(wc3_dust_protection_reach, protection_adds_armor_to_friends_whose_collision_reaches_the_area) {
    static ItemData_t const scroll = { .abilList = "AIda" };
    dprFixture_t fix = dpr_begin();
    edict_t *inside = dpr_unit(580, 31, 0);
    edict_t *edge = dpr_unit(630, 31, 0);
    edict_t *outside = dpr_unit(640, 31, 0);
    edict_t *hostile = dpr_unit(500, 31, 1);

    dpr_use(fix.caster, MAKEFOURCC('s','p','r','o'), &scroll);
    T_FEQ(G_UnitArmorValue(fix.caster), 4, 0.001f);
    T_FEQ(G_UnitArmorValue(inside), 4, 0.001f);
    T_FEQ(G_UnitArmorValue(edge), 4, 0.001f);
    T_FEQ(G_UnitArmorValue(outside), 2, 0.001f);
    T_FEQ(G_UnitArmorValue(hostile), 2, 0.001f);
    T_NOT_NULL(unit_findstatus(edge, MAKEFOURCC('B','d','e','f')));
    T_NULL(unit_findstatus(outside, MAKEFOURCC('B','d','e','f')));
    dpr_end(&fix);
}
#endif
