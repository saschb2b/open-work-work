#ifdef BZ_TESTS
/*
 * A harvesting worker's order on its way back (#1721). In 1.29.2 (tools/parity/probes/econ-return-order.j) a Peasant
 * leaving the mine, and a Peasant or Ghoul leaving its tree with a full load, takes the target order resumeharvesting
 * (852017) on its drop-off, and at the deposit the target order harvest on the mine or tree again; each fires the
 * issued-target-order events. Open Work Work kept harvest the whole way and fired nothing.
 */
#include "t_utils.h"

void SP_monster_tree(edict_t *self);

#define RTO_CELLS 64 // pathing cells per side of the open test map, 2048 world units
#define RTO_FRAMES 300 // server frames of 100 ms a run lasts, 30 s: several gold trips, a full lumber trip
#define RTO_LEGS 32 // order changes recorded per run

static char const rto_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"Rng1\"\nC;Y1;X10;K\"Dur1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\nC;Y2;X3;K1\nC;Y2;X6;K12500\nC;Y2;X7;K1\nC;Y2;X8;K1\n"
    "C;Y3;X1;K\"Ahar\"\nC;Y3;X2;K\"Ahar\"\nC;Y3;X3;K1\nC;Y3;X4;K\"tree,alive,dead\"\n"
    "C;Y3;X5;K900\nC;Y3;X6;K1\nC;Y3;X7;K10\nC;Y3;X8;K10\nC;Y3;X9;K116\nC;Y3;X10;K1.1\nE\n";

static uint8_t rto_pathmap[RTO_CELLS * RTO_CELLS];

/* A run's order changes: the current order after the change, its target, and the level time in ms. */
typedef struct {
    uint32_t order[RTO_LEGS], target[RTO_LEGS], time[RTO_LEGS];
    uint32_t count, events, event_order[RTO_LEGS], event_target[RTO_LEGS];
} rtoLegs_t;

static edict_t *rto_unit(uint32_t class_id, float x, float y, float collision, cstring_t abilities) {
    static UnitAbilities_t abil[4];
    static uint32_t next;
    edict_t *ent = alloc_test_unit(class_id, x, y);
    UnitAbilities_t *ab = &abil[next++ % 4];
    ab->abilList = abilities;
    ent->data.UnitAbilities = ab, ent->collision = collision, ent->s.player = 0;
    ent->health.value = ent->health.max_value = 1000.0f;
    return ent;
}

/* An open world with a Town Hall at the origin and a harvesting Peasant beside it. */
static edict_t *rto_world(void) {
    static UnitWeapons_t weapons = { .attack1 = { .damagePoint = 0.433f, .backswingPoint = 0.567f } };
    edict_t *hall, *ent;
    reset_entities(); setup_test_world(); level.time = 0;
    memset(rto_pathmap, 0, sizeof(rto_pathmap));
    CM_SetupTestPathmap(RTO_CELLS, RTO_CELLS, rto_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024.0f, -1024.0f}, .max = {1024.0f, 1024.0f}));
    hall = rto_unit(MAKEFOURCC('h','t','o','w'), 0, 0, 64.0f, "Argl");
    hall->movetype = MOVETYPE_NONE, hall->s.model = 1;
    gi.LinkEntity(hall);
    ent = rto_unit(MAKEFOURCC('h','p','e','a'), -120.0f, 0, 16.0f, "Ahar");
    ent->movetype = MOVETYPE_STEP, ent->unitinfo.MoveSpeed = 190.0f, ent->data.UnitWeapons = &weapons;
    ent->stand = unit_stand, ent->die = unit_die, ent->think = monster_think;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

/* Runs the real frame loop and records each change of the worker's current order and its issued-order events. */
static void rto_run(edict_t *ent, rtoLegs_t *legs) {
    uint32_t seen = level.events.write, last = G_ScriptCurrentOrderId(ent);
    FOR_LOOP(frame, RTO_FRAMES) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *evt = G_QueuedEvent(seen);
            if (evt->type == EVENT_UNIT_ISSUED_TARGET_ORDER && evt->edict == ent && legs->events < RTO_LEGS) {
                legs->event_order[legs->events] = (uint32_t)evt->value;
                legs->event_target[legs->events++] = evt->source ? evt->source->class_id : 0;
            }
        }
        if (G_ScriptCurrentOrderId(ent) != last && legs->count < RTO_LEGS) {
            last = G_ScriptCurrentOrderId(ent);
            legs->order[legs->count] = last, legs->time[legs->count++] = level.time;
        }
    }
}

static void rto_install(slkTestData_t **rows, slkTestData_t **old) {
    *rows = parse_slk_string(rto_slk), *old = G_SetSLKRows("AbilityData", *rows);
}

static void rto_restore(slkTestData_t *rows, slkTestData_t *old) {
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* The orders alternate resumeharvesting on the hall and harvest on the resource from the first trip back, each change
 * fired as an issued-target-order event. */
static void rto_expect(rtoLegs_t const *legs, uint32_t resource, uint32_t trips) {
    uint32_t const resume = G_OrderId("resumeharvesting"), harvest = G_OrderId("harvest");
    T_ASSERT(legs->count >= 2 * trips);
    T_EQ(legs->events, legs->count);
    FOR_LOOP(n, legs->count) {
        T_EQ(legs->order[n], n % 2 ? harvest : resume);
        T_EQ(legs->event_order[n], legs->order[n]);
        T_EQ(legs->event_target[n], n % 2 ? resource : MAKEFOURCC('h','t','o','w'));
    }
}

/* A Peasant on gold: resumeharvesting on the Town Hall from the mine, harvest on the mine from the deposit. */
TEST(wc3_return_order, a_gold_worker_resumes_on_the_way_back) {
    slkTestData_t *rows, *old;
    rtoLegs_t legs = {0};
    edict_t *ent, *mine;

    rto_install(&rows, &old);
    ent = rto_world();
    mine = rto_unit(MAKEFOURCC('n','g','o','l'), -430.0f, 0, 64.0f, "Agld");
    mine->resources = 12500, mine->s.player = PLAYER_NEUTRAL_PASSIVE, mine->movetype = MOVETYPE_NONE, mine->s.model = 1;
    gi.LinkEntity(mine);
    T_ASSERT(G_IssueTargetOrderById(ent, G_OrderId("harvest"), mine));
    T_EQ(G_ScriptCurrentOrderId(ent), G_OrderId("harvest"));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    rto_run(ent, &legs);
    T_ASSERT(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] >= 30); /* three trips deposited */
    rto_expect(&legs, MAKEFOURCC('n','g','o','l'), 3);
    rto_restore(rows, old);
}

/* A Peasant on lumber: resumeharvesting on the Town Hall after its tenth chop, harvest on its tree from the deposit. */
TEST(wc3_return_order, a_lumber_worker_resumes_on_the_way_back) {
    slkTestData_t *rows, *old;
    rtoLegs_t legs = {0};
    edict_t *ent, *tree;

    rto_install(&rows, &old);
    ent = rto_world();
    tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), -300.0f, 0.0f);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 500.0f;
    T_ASSERT(G_IssueTargetOrderById(ent, G_OrderId("harvest"), tree));
    T_EQ(G_ScriptCurrentOrderId(ent), G_OrderId("harvest"));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    rto_run(ent, &legs);
    T_ASSERT(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] >= 10); /* a full load deposited */
    rto_expect(&legs, MAKEFOURCC('L','T','l','t'), 1);
    rto_restore(rows, old);
}
#endif
