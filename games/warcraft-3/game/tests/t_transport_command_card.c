#ifdef BZ_TESTS
#include "t_utils.h"

static char const tcc_ability_rows[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"Rng1\"\n"
    "C;Y2;X1;K\"Sch5\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K8\nC;X5;K150\n"
    "C;Y3;X1;K\"Slo3\"\nC;X2;K\"Aloa\"\nC;X3;K1\n"
    "C;Y4;X1;K\"Sdro\"\nC;X2;K\"Adro\"\nC;X3;K1\nE\n";

static void tcc_check(edict_t *ship, bool loaded) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(ship, buttons, sizeof(buttons) / sizeof(*buttons));
    bool load = false, unload = false;
    FOR_LOOP(i, count) {
        gameCommandButton_t const *button = buttons + i;
        if (!strcmp(button->command, "Slo3")) {
            load = true;
            T_ASSERT(!button->disabled);
            T_EQ(button->x, 0);
            T_EQ(button->y, 2);
        } else if (!strcmp(button->command, "Sdro")) {
            unload = true;
            T_ASSERT(!button->disabled);
            T_EQ(button->x, 1);
            T_EQ(button->y, 2);
        }
    }
    T_ASSERT(load);
    T_EQ(unload, loaded);
}

TEST(wc3_transport_command_card, shows_unload_only_while_the_ship_has_passengers) {
    static UnitAbilities_t const abilities = { .abilList = "Sch5,Slo3,Sdro" };
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(tcc_ability_rows), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(
        "[Slo3]\nArt=BTNLoad.blp\nButtonpos=0,2\nTip=Load\n"
        "[Sdro]\nArt=BTNUnload.blp\nButtonpos=1,2\nTip=Unload\n"));
    edict_t *ship = alloc_test_unit(FS_SLKKey("obot"), 256, 256);
    edict_t *first = alloc_test_unit(FS_SLKKey("hfoo"), 256, 256);
    edict_t *second = alloc_test_unit(FS_SLKKey("hfoo"), 256, 256);
    ship->data.UnitAbilities = &abilities;
    gameClient_t *owner = G_GetPlayerEntityByNumber(0)->client;
    ship->s.player = first->s.player = second->s.player = owner->ps.number;
    G_SelectEntity(owner, ship);

    tcc_check(ship, false);
    owner->commands_dirty = false;
    T_ASSERT(S_CargoTryLoad(ship, first));
    T_ASSERT(owner->commands_dirty);
    T_EQ(S_CargoTransportForUnit(first), ship);
    tcc_check(ship, true);
    T_ASSERT(S_CargoTryLoad(ship, second));
    T_ASSERT(S_CargoUnloadAt(ship, 0));
    T_NULL(S_CargoTransportForUnit(first));
    T_EQ(S_CargoTransportForUnit(second), ship);
    tcc_check(ship, true);
    owner->commands_dirty = false;
    T_ASSERT(S_CargoUnloadAt(ship, 0));
    T_ASSERT(owner->commands_dirty);
    T_NULL(S_CargoTransportForUnit(second));
    tcc_check(ship, false);

    G_DeselectEntity(owner, ship);
    G_TestPopAbilityConfig();
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
}
#endif
