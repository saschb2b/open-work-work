#ifdef BZ_TESTS
#include "t_utils.h"

#define CSO_SLOW MAKEFOURCC('A', 'C', 's', 'w')

/* Fixture Peasant models a Neutral Hostile Geomancer with the authored target mask and a shorter cast range. */
static char const cso_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"DataA1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ACsw\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K50\nC;X5;K450\nC;X6;K\"air,ground,enemy\"\n"
    "C;X7;K15\nC;X8;K10\nC;X9;K0.6\nC;X10;K\"Bslo\"\nE\n";

typedef struct {
    slkTestData_t *rows, *old_rows;
    UnitData_t *unit_data;
    bool old_can_sleep;
    float old_cast_point;
    edict_t *creep, *target;
} csoWorld_t;

static csoWorld_t cso_begin(float hour, float gap) {
    csoWorld_t world = {0};
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    world.unit_data = (UnitData_t *)G_UnitData(BZ_WC3_UNIT_PEASANT);
    world.old_can_sleep = world.unit_data->canSleep;
    world.unit_data->canSleep = true;
    world.old_cast_point = world.unit_data->castPoint;
    world.unit_data->castPoint = 0.5f; /* a cast point: a cast over at once ends its order inside the call (#3065) */
    world.rows = parse_slk_string(cso_abilities);
    world.old_rows = G_SetSLKRows("AbilityData", world.rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACsw]\nOrder=slow\n"));
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    world.creep = unit_create(PLAYER_NEUTRAL_AGGRESSIVE, BZ_WC3_UNIT_PEASANT, &(vec2_t){0, 0}, 0.0f);
    T_NOT_NULL(world.creep);
    T_ASSERT(G_ActorAddSkill(world.creep, CSO_SLOW));
    world.creep->mana.value = world.creep->mana.max_value = 500.0f;
    world.target = unit_create(0, BZ_WC3_UNIT_PEASANT, &(vec2_t){0, gap}, 0.0f);
    T_NOT_NULL(world.target);
    world.target->targtype = TARG_GROUND;
    G_PauseUnit(world.target, true);
    return world;
}

static void cso_end(csoWorld_t *world) {
    world->unit_data->canSleep = world->old_can_sleep;
    world->unit_data->castPoint = world->old_cast_point;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", world->old_rows);
    free_slk_rows(world->rows);
}

static bool cso_cast(csoWorld_t const *world) {
    return G_IssueTargetOrderById(world->creep, G_OrderId("slow"), world->target);
}

TEST(wc3_creep_sleep_script_orders, midnight_creation_refuses_slow_until_woken) {
    csoWorld_t world = cso_begin(0.0f, 1600.0f);
    T_ASSERT(G_UnitIsSleeping(world.creep));
    FOR_LOOP(i, 3000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(G_UnitIsSleeping(world.creep));
    T_ASSERT(!cso_cast(&world));
    T_ASSERT(G_UnitIsSleeping(world.creep));
    T_EQ(G_GetCurrentOrderId(world.creep), 0);
    G_UnitWakeUp(world.creep);
    T_ASSERT(cso_cast(&world));
    T_EQ(G_GetCurrentOrderId(world.creep), G_OrderId("slow"));
    cso_end(&world);
}

TEST(wc3_creep_sleep_script_orders, noon_creation_accepts_slow) {
    csoWorld_t world = cso_begin(12.0f, 200.0f);
    T_ASSERT(!G_UnitIsSleeping(world.creep));
    T_ASSERT(cso_cast(&world));
    T_EQ(G_GetCurrentOrderId(world.creep), G_OrderId("slow"));
    cso_end(&world);
}

TEST(wc3_creep_sleep_script_orders, stop_is_accepted_and_keeps_sleep) {
    csoWorld_t world = cso_begin(0.0f, 1600.0f);
    T_ASSERT(G_IssueImmediateOrderById(world.creep, G_OrderId("stop")));
    T_ASSERT(G_UnitIsSleeping(world.creep));
    T_EQ(G_GetCurrentOrderId(world.creep), 0);
    cso_end(&world);
}

TEST(wc3_creep_sleep_script_orders, move_attack_and_autocast_toggles_are_refused) {
    csoWorld_t world = cso_begin(0.0f, 1600.0f);
    T_ASSERT(!G_IssueImmediateOrderById(world.creep, G_OrderId("slowoff")));
    T_ASSERT(!G_IssuePointOrderById(world.creep, G_OrderId("move"), &(vec2_t){200, 0}));
    T_ASSERT(!G_IssueTargetOrderById(world.creep, G_OrderId("attack"), world.target));
    T_ASSERT(G_UnitIsSleeping(world.creep));
    cso_end(&world);
}
#endif
