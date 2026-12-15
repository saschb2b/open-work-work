#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_pawn_handoff, sale_completes_on_the_step_that_enters_reach) {
    static UnitProfile_t const wares = { .sellItems = "spro" };
    static UnitAbilities_t const pawnshop = { .abilList = "Apit" }, pack = { .abilList = "AInv" };
    reset_entities();
    setup_test_world();
    level.time = 100;
    game.clients[0].ps.number = 0;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;

    edict_t *shop = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    UnitBalance_t balance = *shop->data.UnitBalance;
    balance.collision = 50;
    shop->data.UnitBalance = &balance;
    shop->data.UnitProfile = &wares;
    shop->data.UnitAbilities = &pawnshop;
    shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    gi.LinkEntity(shop);

    edict_t *carrier = make_combat_unit(MAKEFOURCC('h','f','o','o'), 100, 273, 0);
    carrier->data.UnitAbilities = &pack;
    carrier->s.player = 0;
    carrier->s.model = 1;
    carrier->movetype = MOVETYPE_STEP;
    carrier->think = monster_think;
    carrier->unitinfo.MoveSpeed = 270;
    carrier->unitinfo.TurnSpeed = 1;
    carrier->collision = 32;
    carrier->facing = M_PI;
    gi.LinkEntity(carrier);

    edict_t *item = alloc_test_unit(MAKEFOURCC('s','p','r','o'), 273, 0);
    SP_SpawnItem(item);
    ItemData_t data = *G_ItemData(item->class_id);
    data.goldcost = 175;
    data.uses = 0;
    data.pawnable = true;
    item->data.ItemData = &data;
    G_AddItemToSlot(carrier, item, 0);

    /* A 27-unit tick from 273 enters the stock 232 reach on the second step. */
    T_ASSERT(G_OrderPawnItem(carrier, item, shop));
    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(M_DistanceToGoal(carrier) > 232);
    T_ASSERT(carrier->s.origin2.x < 273);
    T_ASSERT(G_InventoryItem(carrier, 0) == item);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1000);

    level.time += FRAMETIME;
    G_RunEntities();
    float const arrival = Vector2_distance(&carrier->s.origin2, &shop->s.origin2);
    T_ASSERT(arrival <= 232);
    T_NULL(G_InventoryItem(carrier, 0));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1087);

    level.time += FRAMETIME;
    G_RunEntities();
    T_FEQ(Vector2_distance(&carrier->s.origin2, &shop->s.origin2), arrival, 0.001f);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1087);
    reset_entities();
}
#endif
