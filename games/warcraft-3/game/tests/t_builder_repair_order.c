#ifdef BZ_TESTS
/*
 * A building Peasant's current order (#1706). In 1.29.2 (tools/parity/probes/econ-build-order.j) a Peasant whose Farm
 * site went down took the target order repair (852024) on it, firing the issued-target-order events, and kept it until
 * the Farm was finished, when its order was 0 again with no event. Open Work Work's builder read 0 the whole time, so
 * scripts that tell builders from idle workers by their order saw every building Peasant as idle.
 */
#include "t_utils.h"

void build_build(edict_t *ent);

#define BRO_BUILD_TIME 5 // seconds; the Barracks' build time here, so a run of frames covers it twice

/* RoC's stock Ahrp row: the Human Repair alias whose AbilityData code is Arep. */
static const char bro_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X7;K\"DataE1\"\nC;X8;K\"Rng1\"\nC;X9;K\"targs1\"\n"
    "C;X1;Y2;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K0.35\nC;X4;K1.5\nC;X5;K0\nC;X6;K0.15\nC;X7;K0\nC;X8;K50\n"
    "C;X9;K\"ground,structure,friend,mechanical,nonancient\"\n"
    "E\n";

static uint32_t const bro_barracks = MAKEFOURCC('h', 'b', 'a', 'r');

/* A Peasant's data, kept alive for the run. */
typedef struct {
    UnitData_t data;
    UnitProfile_t profile;
    UnitAbilities_t abils;
    UnitBalance_t balance;
    edict_t *worker, *site;
    uint32_t events; /* issued-target-order events of the worker for repair on the site, from the placement */
    uint32_t casts;  /* Repair's CHANNEL, CAST and EFFECT after that order, naming the site but not its place (#3201) */
} broRun_t;

/* A Peasant with ABILS walks no farther than its site and places a Barracks. */
static void bro_place(broRun_t *r, cstring_t abils) {
    gameClient_t *client = &game.clients[0];
    vec2_t point = { 64.0f, 64.0f };
    uint32_t seen;

    setup_test_world();
    r->worker = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), -128.0f, -128.0f);
    r->data = *r->worker->data.UnitData, r->data.race = STR_HUMAN;
    r->profile = (UnitProfile_t){ .builds = "hbar" };
    r->abils = (UnitAbilities_t){ .abilList = abils };
    r->worker->data.UnitData = &r->data;
    r->worker->data.UnitProfile = &r->profile;
    r->worker->data.UnitAbilities = &r->abils;
    r->worker->s.player = client->ps.number;
    r->worker->svflags |= SVF_MONSTER;
    r->worker->movetype = MOVETYPE_STEP;
    r->worker->stand = unit_stand;
    r->worker->think = monster_think;
    r->worker->collision = 16.0f;
    gi.LinkEntity(r->worker);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = G_UnitBalance(bro_barracks)->goldCost;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = G_UnitBalance(bro_barracks)->lumberCost;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;

    T_ASSERT(G_IssueBuildOrder(r->worker, bro_barracks, &point));
    r->worker->s.origin2 = r->worker->goalentity->s.origin2;
    seen = level.events.write;
    build_build(r->worker);
    r->site = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->s.class_id == bro_barracks && ent != r->worker) r->site = ent;
    T_NOT_NULL(r->site);
    for (r->events = r->casts = 0; seen < level.events.write; seen++) {
        gameEvent_t const *evt = G_QueuedEvent(seen);
        r->casts += r->events && evt->type == EVENT_UNIT_SPELL_CHANNEL + r->casts && evt->edict == r->worker &&
            evt->source == r->site && !evt->has_point && evt->value == (int32_t)MAKEFOURCC('A','h','r','p');
        r->events += evt->type == EVENT_UNIT_ISSUED_TARGET_ORDER && evt->edict == r->worker && r->site &&
            evt->source == r->site && evt->value == (int32_t)G_OrderId("repair");
    }
    if (!r->site) return;
    r->balance = *r->site->data.UnitBalance, r->balance.buildTime = BRO_BUILD_TIME;
    r->site->data.UnitBalance = &r->balance;
}

static void bro_run(void) {
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    FOR_LOOP(frame, BRO_BUILD_TIME * 1000 / FRAMETIME * 2) globals.RunFrame();
}

/* The Peasant reads repair on its site from the placement, fired once as a target order, and 0 once it is built. */
TEST(wc3_builder_repair_order, a_building_peasant_reads_repair) {
    slkTestData_t *rows = parse_slk_string(bro_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    broRun_t r;

    bro_place(&r, "AHbu,Ahrp");
    T_ASSERT(r.site && G_GetConstruction(r.site));
    T_EQ(G_ScriptCurrentOrderId(r.worker), G_OrderId("repair"));
    T_EQ(r.events, 1u);
    T_EQ(r.casts, 3u);
    bro_run();
    T_ASSERT(r.site && r.site->inuse && !G_GetConstruction(r.site)); /* built */
    T_EQ(G_ScriptCurrentOrderId(r.worker), 0u);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A builder without Repair places the foundation and stands idle beside it: order 0, no repair event. */
TEST(wc3_builder_repair_order, a_builder_without_repair_reads_nothing) {
    slkTestData_t *rows = parse_slk_string(bro_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    broRun_t r;

    bro_place(&r, "AHbu");
    T_ASSERT(r.site && G_GetConstruction(r.site));
    T_EQ(G_ScriptCurrentOrderId(r.worker), 0u);
    T_EQ(r.events, 0u);
    T_EQ(r.casts, 0u);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
