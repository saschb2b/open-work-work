#ifdef BZ_TESTS
/*
 * A new Acolyte or Wisp's first gold (#1680). In 1.29.2 an Acolyte's first 10 gold come 5 s after it starts mining a
 * Haunted Gold Mine, and a Wisp's 4.35 to 5.0 s after it enters an Entangled Gold Mine; later loads come every 5.0 s.
 * Here the Haunted mine's clock ran on while no Acolyte worked it, and the Entangled mine's slot rotation turned on
 * while it was empty, so the first gold came 1 to 2 s early (econ-trip.j on Lost Temple).
 */
#include "t_utils.h"

#define FMI_START 2300 // ms of level time the worker starts mining: mid-way between the mines' 1.0 s ticks
#define FMI_FRAMES 200 // server frames of 100 ms a run lasts, 20 s: the first load and two more

static char const fmi_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\nC;X6;K0\n"
    "C;X1;Y3;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K5\nC;X6;K200\n"
    "C;X1;Y4;K\"Aaha\"\nC;X2;K\"Aaha\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y5;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K10\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y6;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K5\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "E\n";

/* The level times, in ms, at which the player's gold went up during a run. */
typedef struct {
    uint32_t at[8], count;
} fmiIncome_t;

static edict_t *fmi_parent(void) {
    static UnitAbilities_t const ab = { .abilList = "Agld" };
    edict_t *parent = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
    parent->data.UnitAbilities = &ab, parent->resources = 12500;
    parent->health.value = parent->health.max_value = 9600.0f;
    return parent;
}

/* Runs `mine` from level time 0, calling `start` at FMI_START, and records each rise of client 0's gold. */
static fmiIncome_t fmi_run(edict_t *mine, void (*run)(edict_t *), void (*start)(edict_t *), edict_t *worker) {
    gameClient_t *client = &game.clients[0];
    fmiIncome_t inc = { 0 };
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    for (level.time = 0; level.time < FMI_FRAMES * FRAMETIME; level.time += FRAMETIME) {
        int32_t const before = client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
        if (level.time == FMI_START)
            start(worker);
        run(mine);
        if (client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] > before && inc.count < 8)
            inc.at[inc.count++] = level.time;
    }
    return inc;
}

static edict_t *fmi_mine;

static void fmi_acolyte_start(edict_t *aco) {
    T_ASSERT(S_AcolyteHarvestOrder(aco, fmi_mine));
    aco->currentmove->think(aco);
    T_ASSERT(S_AcolyteHarvestIsActive(aco));
}

static void fmi_wisp_start(edict_t *wisp) {
    T_ASSERT(S_CargoTryLoad(fmi_mine, wisp));
    T_EQ(S_CargoTransportForUnit(wisp), fmi_mine);
}

static void fmi_entangled_run(edict_t *mine) { G_RunEntity(mine); }

#include "t_mine_entry_clock.inc"

/* An Acolyte that starts on a Haunted Gold Mine the mine's clock has run on for 2.3 s: its first 10 gold come about
 * 5 s later, as in 1.29.2, not at the clock's next 5 s mark 2.7 s later. */
TEST(wc3_first_mine_income, an_acolytes_first_gold_comes_five_seconds_after_it_starts) {
    slkTestData_t *rows = parse_slk_string(fmi_slk), *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_bgm = { .abilList = "Abgm" }, ab_aha = { .abilList = "Aaha" };
    edict_t *aco;
    fmiIncome_t inc;

    reset_entities(); setup_test_world(); level.time = 0;
    fmi_mine = alloc_test_unit(MAKEFOURCC('u','g','o','l'), 0, 0);
    fmi_mine->data.UnitAbilities = &ab_bgm, fmi_mine->s.player = game.clients[0].ps.number;
    fmi_mine->health.value = fmi_mine->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(fmi_mine, fmi_parent()));
    aco = alloc_test_unit(MAKEFOURCC('u','a','c','o'), 0, 0);
    aco->data.UnitAbilities = &ab_aha, aco->s.player = game.clients[0].ps.number;
    aco->stand = unit_stand, aco->collision = 16.0f, aco->unitinfo.MoveSpeed = 100.0f;
    unit_stand(aco);
    inc = fmi_run(fmi_mine, blight_mine_think, fmi_acolyte_start, aco);
    T_ASSERT(inc.count >= 3);
    /* The clock rested last on the frame before; 1.29.2 paid 4.85 to 4.9 s after the Acolyte reached the mine. */
    T_ASSERT(inc.at[0] >= FMI_START + 4900 && inc.at[0] <= FMI_START + 5000);
    FOR_LOOP(i, inc.count - 1)
        T_EQ(inc.at[i + 1] - inc.at[i], 5000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* A Wisp that enters an Entangled Gold Mine whose 1.0 s slot rotation has turned on for 2.3 s: its slot comes round
 * 4 to 5 s later (1.29.2: 4.35 to 5.0 s), then every 5.0 s; it came round 1.7 s later. */
TEST(wc3_first_mine_income, a_wisps_first_gold_comes_four_to_five_seconds_after_it_enters) {
    slkTestData_t *rows = parse_slk_string(fmi_slk), *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_egm = { .abilList = "Aegm,Aenc" }, ab_wisp = { .abilList = "Awha" };
    edict_t *wisp;
    fmiIncome_t inc;

    reset_entities(); setup_test_world(); level.time = 0;
    fmi_mine = alloc_test_unit(MAKEFOURCC('e','g','o','l'), 0, 0);
    fmi_mine->data.UnitAbilities = &ab_egm, fmi_mine->think = monster_think, fmi_mine->s.player = game.clients[0].ps.number;
    fmi_mine->health.value = fmi_mine->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(fmi_mine, fmi_parent()));
    wisp = alloc_test_unit(MAKEFOURCC('e','w','s','p'), 0, 0);
    wisp->data.UnitAbilities = &ab_wisp, wisp->s.player = game.clients[0].ps.number, wisp->stand = unit_stand;
    wisp->collision = 16.0f, wisp->health.value = wisp->health.max_value = 120, wisp->targtype = TARG_GROUND;
    unit_stand(wisp);
    inc = fmi_run(fmi_mine, fmi_entangled_run, fmi_wisp_start, wisp);
    T_ASSERT(inc.count >= 3);
    T_ASSERT(inc.at[0] >= FMI_START + 4000 && inc.at[0] <= FMI_START + 5000);
    FOR_LOOP(i, inc.count - 1)
        T_EQ(inc.at[i + 1] - inc.at[i], 5000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
