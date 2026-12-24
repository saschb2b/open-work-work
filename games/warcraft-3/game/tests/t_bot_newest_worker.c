/* #1295. 1.29.2's harvest passes take the newest idle worker first, whatever its distance from the hall (Plunder
 * Isle, custom script ClearHarvestAI + HarvestGold(0, 7), or HarvestGold(0, 5) + HarvestWood(0, 2), every second; probes
 * goldorder and woodorder): with the five starting Peasants at work, six new ones A..F made 0.02 s apart in a line
 * from the hall, the pass sent F and then E, both when F stood farthest and when it stood nearest. The engine sent
 * the worker nearest the town first. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"

void unit_stand(edict_t *self);
void SP_monster_tree(edict_t *self);

#define BNW_PLAYER 2 // Computer slot
#define BNW_WORKERS 6 // the probe's new Peasants A..F
#define BNW_QUOTA 2 // workers one pass may send: the probes' quotas less the starting Peasants at work

static edict_t *bnw_made[BNW_WORKERS];

/* The town (a hall at the origin, a gold mine, a tree) and A..F made in that order on a line west of the hall, A
 * nearest when `newest_far`, else F nearest. */
static void bnw_begin(bool newest_far) {
    static UnitAbilities_t const deposit = { .abilList = "Agld" };
    static UnitAbilities_t const gather = { .abilList = "Ahar" };
    edict_t *hall, *mine, *tree;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[BNW_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[BNW_PLAYER].jass.controller = 1;
    game.clients[BNW_PLAYER].ps.number = BNW_PLAYER;
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = BNW_PLAYER; hall->svflags |= SVF_MONSTER; hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &deposit; mine->resources = 10000;
    tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), -704, 448);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE; tree->health.value = tree->health.max_value = 100;
    FOR_LOOP(i, BNW_WORKERS) {
        float const x = -500.0f - 200.0f * (float)(newest_far ? i : BNW_WORKERS - 1 - i);
        bnw_made[i] = unit_create(BNW_PLAYER, MAKEFOURCC('h','p','e','a'), &MAKE(vec2_t, x, 300), 270);
        bnw_made[i]->data.UnitAbilities = &gather;
        bnw_made[i]->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    }
}

static void bnw_end(void) {
    G_BotStop(BNW_PLAYER);
    game.clients[BNW_PLAYER].jass.controller = 0;
    reset_entities();
}

/* One ClearHarvestAI pass of BNW_QUOTA workers: the workers it gave their harvest or smart order, in order, must be
 * F then E. */
static void bnw_pass(bool gold) {
    uint32_t from = level.events.write, next = 0;
    G_BotClearHarvest(&game.clients[BNW_PLAYER].ps);
    G_BotHarvest(&game.clients[BNW_PLAYER].ps, 0, BNW_QUOTA, gold);
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER || (event->value != 851971 && event->value != 852018))
            continue;
        T_ASSERT(next < BNW_QUOTA);
        if (next < BNW_QUOTA) T_EQ(event->edict, bnw_made[BNW_WORKERS - 1 - next]);
        ++next;
    }
    T_EQ(next, BNW_QUOTA);
}

/* goldorder s1 and s2: F and E to the mine, F the farthest from the hall and then the nearest. */
TEST(wc3_bot_newest_worker, a_gold_pass_takes_the_newest_workers_first) {
    bnw_begin(true);
    bnw_pass(true);
    bnw_end();
    bnw_begin(false);
    bnw_pass(true);
    bnw_end();
}

/* woodorder s1 and s2: the same for the trees. */
TEST(wc3_bot_newest_worker, a_wood_pass_takes_the_newest_workers_first) {
    bnw_begin(true);
    bnw_pass(false);
    bnw_end();
    bnw_begin(false);
    bnw_pass(false);
    bnw_end();
}
#endif
