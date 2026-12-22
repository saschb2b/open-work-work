#ifdef BZ_TESTS
/* #3304: the seats of a hold go by the passenger's cargoSize in UnitData, a Siege Engine's 4 and a Footman's 1. Ours
 * counted heads, so a Zeppelin of eight took two Siege Engines and two Footmen. Measured in 1.29.2 with
 * tools/parity/probes/hold-seats.j; see docs/games/warcraft-3/hold-panel.md. */
#include "t_utils.h"

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *holder;
    UnitData_t size[8];
    uint32_t made;
} hsaFixture_t;

/* A Zeppelin of eight seats with its Load and Unload buttons. */
static void hsa_begin(hsaFixture_t *f) {
    static UnitAbilities_t const skills = { .abilList = "Sch3,Slo3,Sdro" };
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    f->rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;Y2;X1;K\"Sch3\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K8\n"
        "C;Y3;X1;K\"Slo3\"\nC;X2;K\"Aloa\"\nC;X3;K1\n"
        "C;Y4;X1;K\"Sdro\"\nC;X2;K\"Adro\"\nC;X3;K1\nE\n");
    f->old = G_SetSLKRows("AbilityData", f->rows);
    T_ASSERT(G_TestPushAbilityConfig("[Slo3]\nArt=BTNLoad.blp\nButtonpos=0,2\nTip=Load\n"
                                     "[Sdro]\nArt=BTNUnload.blp\nButtonpos=1,2\nTip=Unload\n"));
    f->holder = alloc_test_unit(FS_SLKKey("nzep"), 256, 256);
    f->holder->data.UnitAbilities = &skills;
    f->holder->svflags |= SVF_MONSTER;
}

static void hsa_end(hsaFixture_t *f) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", f->old);
    free_slk_rows(f->rows);
}

/* A unit of `size` seats beside the holder. */
static edict_t *hsa_unit(hsaFixture_t *f, int32_t size) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("ogru"), 256, 256);
    UnitData_t *data = f->size + f->made++;
    if (unit->data.UnitData) *data = *unit->data.UnitData;
    data->cargoSize = size;
    unit->data.UnitData = data;
    unit->s.player = f->holder->s.player;
    return unit;
}

/* The taken seats of the bar above the holder, as its owner is sent them. */
static uint32_t hsa_bar(hsaFixture_t *f) {
    entityState_t state = f->holder->s;
    state.model = 1;
    globals.CustomizeEntity(f->holder->s.player, f->holder, &state);
    return EntityCargoCount(state.stats[ENT_CARGO]);
}

static bool hsa_load_button(hsaFixture_t *f) {
    gameCommandButton_t buttons[12];
    FOR_LOOP(i, G_GetCommandButtons(f->holder, buttons, 12)) if (!strcmp(buttons[i].command, "Slo3")) return true;
    return false;
}

TEST(wc3_hold_seats, a_large_unit_needs_that_many_free_seats) {
    hsaFixture_t f;
    hsa_begin(&f);
    edict_t *siege = hsa_unit(&f, 4), *foot = hsa_unit(&f, 1), *second = hsa_unit(&f, 4), *mortar = hsa_unit(&f, 2);
    edict_t *extra = hsa_unit(&f, 2), *last = hsa_unit(&f, 1);
    T_EQ(hsa_bar(&f), 0);
    T_ASSERT(S_CargoTryLoad(f.holder, siege));
    T_EQ(hsa_bar(&f), 4);
    T_ASSERT(S_CargoTryLoad(f.holder, foot));
    T_ASSERT(!S_CargoTryLoad(f.holder, second)); /* 4 + 1 + 4 */
    T_ASSERT(S_CargoTryLoad(f.holder, mortar));
    T_EQ(hsa_bar(&f), 7);
    T_ASSERT(!S_CargoTryLoad(f.holder, extra)); /* one seat is left, for a small one */
    T_ASSERT(hsa_load_button(&f));
    T_ASSERT(S_CargoTryLoad(f.holder, last));
    T_EQ(G_GetCargo(f.holder)->count, 4);
    T_EQ(hsa_bar(&f), 8);
    T_ASSERT(!hsa_load_button(&f)); /* full with four units aboard */
    T_ASSERT(S_CargoUnloadAt(f.holder, 0)); /* the Siege Engine's four come free together */
    T_EQ(hsa_bar(&f), 4);
    T_ASSERT(S_CargoTryLoad(f.holder, second));
    T_EQ(hsa_bar(&f), 8);
    hsa_end(&f);
}

/* 1.29.2 lets no unit without a cargoSize aboard, which is 0 in a map or "-" in the stock table (a Footman of size 0 on
 * input-hold-panel.j's map e, neither alive in a Zeppelin nor dead in a Meat Wagon). Ours gave such a one a seat. */
TEST(wc3_hold_seats, a_unit_without_a_size_stays_out) {
    hsaFixture_t f;
    hsa_begin(&f);
    edict_t *ward = hsa_unit(&f, 0), *foot = hsa_unit(&f, 1);
    T_ASSERT(!S_CargoTryLoad(f.holder, ward));
    T_ASSERT(!S_CargoOrderBoard(ward, f.holder));
    T_ASSERT(S_CargoTryLoad(f.holder, foot));
    T_EQ(hsa_bar(&f), 1);
    hsa_end(&f);
}
#endif
