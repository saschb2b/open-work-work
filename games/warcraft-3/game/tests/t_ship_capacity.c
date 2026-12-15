#ifdef BZ_TESTS
#include "t_utils.h"

static void ship_loaded_card(edict_t *ship, bool room) {
    gameCommandButton_t buttons[12];
    uint8_t count = G_GetCommandButtons(ship, buttons, 12);
    bool load = false, unload = false;
    FOR_LOOP(i, count) {
        if (!strcmp(buttons[i].command, "Slo3")) load = true;
        if (!strcmp(buttons[i].command, "Sdro")) unload = true;
    }
    T_EQ(load, room);
    T_ASSERT(unload);
}

/* Sch5 has ten seats in both archives. Exercise the last two through real boarding and pointer fixups. */
TEST(wc3_ship_capacity, full_hold_survives_reload_unload_and_death) {
    static UnitAbilities_t const skills = { .abilList = "Sch5,Slo3,Sdro" };
    cstring_t file = Test_TempPath("ship-full.bin");
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;Y2;X1;K\"Sch5\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K10\n"
        "C;Y3;X1;K\"Slo3\"\nC;X2;K\"Aloa\"\nC;X3;K1\n"
        "C;Y4;X1;K\"Sdro\"\nC;X2;K\"Adro\"\nC;X3;K1\nE\n");
    T_ASSERT(G_TestPushAbilityConfig(
        "[Slo3]\nArt=BTNLoad.blp\nButtonpos=0,2\nTip=Load\n"
        "[Sdro]\nArt=BTNUnload.blp\nButtonpos=1,2\nTip=Unload\n"));
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *ship = alloc_test_unit(FS_SLKKey("obot"), 256, 256);
    edict_t *units[10];
    ship->data.UnitAbilities = &skills;
    ship->svflags |= SVF_MONSTER;
    edict_t *extra = alloc_test_unit(FS_SLKKey("ogru"), 256, 256);
    extra->s.player = ship->s.player + 1;
    T_ASSERT(!S_CargoTryLoad(ship, extra));
    extra->s.player = ship->s.player;
    FOR_LOOP(i, 10) {
        units[i] = alloc_test_unit(FS_SLKKey("ogru"), 256, 256);
        units[i]->s.player = ship->s.player;
        T_ASSERT(S_CargoTryLoad(ship, units[i]));
    }
    T_ASSERT(!S_CargoTryLoad(ship, extra));
    ship_loaded_card(ship, false);
    entityState_t state = ship->s;
    state.model = 1;
    globals.CustomizeEntity(ship->s.player, ship, &state);
    T_EQ(state.stats[ENT_CARGO], EntityCargoPack(10, 10));
    globals.CustomizeEntity(ship->s.player + 1, ship, &state);
    T_ASSERT(state.flags & EF_HOVER_HEALTH);
    T_EQ(state.stats[ENT_CARGO], 0);
    T_ASSERT(WriteGame(file));
    T_ASSERT(S_CargoUnloadAt(ship, 9));
    ship_loaded_card(ship, true);
    T_ASSERT(ReadGame(file));
    T_EQ(G_GetCargo(ship)->count, 10);
    FOR_LOOP(i, G_GetCargo(ship)->count) {
        T_EQ(G_GetCargo(ship)->units[i], units[i]);
        T_EQ(S_CargoTransportForUnit(units[i]), ship);
    }
    T_ASSERT(S_CargoUnloadAt(ship, 8));
    T_EQ(G_GetCargo(ship)->units[G_GetCargo(ship)->count - 1], units[9]);
    unit_die(ship, NULL);
    FOR_LOOP(i, 10) {
        T_NULL(S_CargoTransportForUnit(units[i]));
        T_ASSERT(!(units[i]->s.renderfx & RF_HIDDEN));
    }
    remove(file);
    G_TestPopAbilityConfig();
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
}

/* A smaller map-authored hold still stops at its own DataA1. */
TEST(wc3_ship_capacity, smaller_hold_reuses_only_vacated_seats) {
    static UnitAbilities_t const skills = { .abilList = "Acar" };
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;Y2;X1;K\"Acar\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K2\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *ship = alloc_test_unit(FS_SLKKey("nzep"), 256, 256);
    ship->data.UnitAbilities = &skills;
    edict_t *a = alloc_test_unit(FS_SLKKey("ogru"), 256, 256);
    edict_t *b = alloc_test_unit(FS_SLKKey("ogru"), 256, 256);
    edict_t *c = alloc_test_unit(FS_SLKKey("ogru"), 256, 256);
    T_ASSERT(S_CargoTryLoad(ship, a));
    T_ASSERT(S_CargoTryLoad(ship, b));
    T_ASSERT(!S_CargoTryLoad(ship, c));
    T_ASSERT(S_CargoUnloadAt(ship, 0));
    T_ASSERT(S_CargoTryLoad(ship, c));
    T_EQ(G_GetCargo(ship)->count, 2);
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
}

TEST(wc3_ship_capacity, rejects_eight_slot_save_header) {
    cstring_t file = Test_TempPath("ship-old.bin");
    setup_test_world();
    T_ASSERT(WriteGame(file));
    FILE *stream = fopen(file, "r+b");
    T_NOT_NULL(stream);
#ifdef __EMSCRIPTEN__
    uint32_t version = 142;
#else
    uint32_t version = 282;
#endif
    T_EQ(fseek(stream, sizeof(uint32_t), SEEK_SET), 0);
    T_EQ(fwrite(&version, sizeof(version), 1, stream), 1);
    fclose(stream);
    T_ASSERT(!ReadGame(file));
    remove(file);
}
#endif
