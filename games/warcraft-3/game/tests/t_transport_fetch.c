#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_cargo_load.h"
#include "../skills/s_cargo_query.h"
#include "t_zeppelin_fixture.h"

void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);
void CM_ProcessPathJobs(uint32_t work_budget);

/* #3002, #3327: a unit that is sent aboard a transport. In 1.29.2 (tools/parity/probes/zeppelin-fetch.j, ship-fetch.j) it
 * keeps its order and walks up to FollowRange, while the Zeppelin raises a `load` of its own at the nearest unit that waits,
 * one after the other, and takes up again what it was doing. Ours stood still: the unit walked under it, went aboard with
 * no stop event and kept its order inside. A ship calls the unit with a `board` order and lies at the shore for it. */

#define ZFT_FRAMES 150 // frames; 15 s, several times what any case takes
#define ZFT_RANGE 300.0f // world units; FollowRange of the stock MiscGame.txt

typedef struct {
    zloFix_t base;
    float follow;
    edict_t *zep, *foot[3];
} zftFix_t;

/* The Zeppelin at the origin and `count` Footmen of its player on the x axis at `x`. */
static void zft_begin(zftFix_t *fix, float const *x, uint32_t count) {
    static UnitAbilities_t const defend = { .abilList = "Adef" };
    zlo_setup(&fix->base);
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"));
    fix->follow = game.constants.followRange;
    game.constants.followRange = ZFT_RANGE;
    fix->zep = zlo_zeppelin();
    FOR_LOOP(i, count) fix->foot[i] = zlo_unit(MAKEFOURCC('h','f','o','o'), x[i], 0, &defend, 31.0f);
    zlo_flush();
}

static void zft_end(zftFix_t *fix) {
    game.constants.followRange = fix->follow;
    G_TestPopAbilityConfig();
    zlo_done(&fix->base);
}

static void zft_step(void) {
    level.time += FRAMETIME;
    CM_ProcessPathJobs(65536);
    G_RunEntities();
}

static uint32_t zft_until_aboard(edict_t *unit) {
    uint32_t frames = 0;
    while (frames < ZFT_FRAMES && !S_CargoTransportForUnit(unit)) zft_step(), frames++;
    return frames;
}

TEST(wc3_transport_fetch, a_zeppelin_comes_for_a_unit_that_is_sent_aboard) {
    static cstring_t const orders[] = { "smart", "board" };
    FOR_LOOP(i, 2) {
        char seen[128];
        zftFix_t fix;
        zft_begin(&fix, &(float){ 900.0f }, 1);
        T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], orders[i], fix.zep, false, 0));
        zft_step();
        zlo_events(fix.zep, seen, sizeof(seen));
        T_STREQ(seen, "load ");
        T_EQ(G_GetCurrentOrderId(fix.zep), G_OrderId("load"));
        T_EQ(G_GetCurrentOrderId(fix.foot[0]), G_OrderId(orders[i]));
        zlo_flush();
        T_ASSERT(zft_until_aboard(fix.foot[0]) < 25); /* 721 between their reaches at twice 270 a second */
        T_ASSERT(fix.zep->s.origin2.x > 200.0f && fix.foot[0]->s.origin2.x < 700.0f); /* both went */
        zlo_events(fix.foot[0], seen, sizeof(seen));
        T_STREQ(seen, "stop undefend ");
        T_EQ(G_GetCurrentOrderId(fix.foot[0]), 0u);
        zft_step();
        T_EQ(G_GetCurrentOrderId(fix.zep), 0u);
        zft_end(&fix);
    }
}

/* Within FollowRange of the Zeppelin the unit stands. It was in at once, without a `load` or a stop (#3327). */
TEST(wc3_transport_fetch, a_unit_beside_the_zeppelin_stands_and_is_taken) {
    char seen[128];
    zftFix_t fix;
    zft_begin(&fix, &(float){ 300.0f }, 1);
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    T_ASSERT(!S_CargoTransportForUnit(fix.foot[0]));
    T_ASSERT(zft_until_aboard(fix.foot[0]) < ZFT_FRAMES);
    T_FEQ(fix.foot[0]->s.origin2.x, 300.0f, 0.01f);
    zlo_events(fix.foot[0], seen, sizeof(seen));
    T_STREQ(seen, "smart stop undefend ");
    zft_end(&fix);
}

/* The first sent is the farther one. Each is taken under a `load` of its own. */
TEST(wc3_transport_fetch, the_nearest_unit_is_fetched_first) {
    char seen[128];
    zftFix_t fix;
    zft_begin(&fix, (float[]){ -700.0f, 320.0f }, 2);
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[1], "smart", fix.zep, false, 0));
    zft_step();
    T_EQ(G_GetIssuedOrderTarget(fix.zep), fix.foot[1]);
    zft_until_aboard(fix.foot[1]);
    T_ASSERT(!S_CargoTransportForUnit(fix.foot[0]));
    T_EQ(G_GetIssuedOrderTarget(fix.zep), fix.foot[0]);
    zft_until_aboard(fix.foot[0]);
    T_EQ(S_CargoSeatsTaken(fix.zep), 2u);
    zlo_events(fix.zep, seen, sizeof(seen));
    T_STREQ(seen, "load load ");
    zft_end(&fix);
}

TEST(wc3_transport_fetch, the_transport_goes_on_with_its_move) {
    char seen[128];
    zftFix_t fix;
    zft_begin(&fix, &(float){ -500.0f }, 1);
    T_ASSERT(G_IssueUnitPointOrder(fix.zep, "move", &MAKE(vec2_t, 900.0f, 0.0f), false, 0, 0.0f));
    zft_step();
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    zft_until_aboard(fix.foot[0]);
    float const from = fix.zep->s.origin2.x;
    zft_step();
    T_EQ(G_GetCurrentOrderId(fix.zep), G_OrderId("move"));
    zft_step(), zft_step();
    T_ASSERT(fix.zep->s.origin2.x > from);
    zlo_events(fix.zep, seen, sizeof(seen));
    T_STREQ(seen, "move load move ");
    zft_end(&fix);
}

/* An order for the transport, or a pause, ends the unit's order at once. */
TEST(wc3_transport_fetch, a_transport_that_is_sent_elsewhere_leaves_the_unit) {
    FOR_LOOP(i, 3) {
        char seen[128];
        zftFix_t fix;
        zft_begin(&fix, &(float){ 900.0f }, 1);
        T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
        zft_step(), zft_step();
        zlo_flush();
        if (i == 0) T_ASSERT(unit_issueimmediateorder(fix.zep, "stop"));
        if (i == 1) T_ASSERT(G_IssueUnitPointOrder(fix.zep, "move", &MAKE(vec2_t, 0.0f, 500.0f), false, 0, 0.0f));
        if (i == 2) G_PauseUnit(fix.zep, true), S_CargoHolderPaused(fix.zep);
        T_EQ(G_GetCurrentOrderId(fix.foot[0]), 0u);
        zlo_events(fix.foot[0], seen, sizeof(seen));
        T_STREQ(seen, "");
        float const x = fix.foot[0]->s.origin2.x;
        FOR_LOOP(k, 5) zft_step();
        T_FEQ(fix.foot[0]->s.origin2.x, x, 0.01f);
        T_ASSERT(!S_CargoTransportForUnit(fix.foot[0]));
        zft_end(&fix);
    }
}

/* The Zeppelin stops, with an event, when its unit is sent elsewhere, and with none when the unit dies. */
TEST(wc3_transport_fetch, a_unit_that_no_longer_waits_is_left) {
    FOR_LOOP(i, 2) {
        char seen[128];
        zftFix_t fix;
        zft_begin(&fix, &(float){ 900.0f }, 1);
        T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
        zft_step(), zft_step();
        zlo_flush();
        if (i) unit_die(fix.foot[0], NULL);
        else T_ASSERT(unit_issueimmediateorder(fix.foot[0], "stop"));
        zft_step();
        zlo_events(fix.zep, seen, sizeof(seen));
        T_STREQ(seen, i ? "" : "stop ");
        T_EQ(G_GetCurrentOrderId(fix.zep), 0u);
        float const x = fix.zep->s.origin2.x;
        FOR_LOOP(k, 5) zft_step();
        T_FEQ(fix.zep->s.origin2.x, x, 0.01f);
        zft_end(&fix);
    }
}

/* A transport that does not fly gives the unit a `board` order. The unit stands until it lies there and gets no stop. */
TEST(wc3_transport_fetch, a_ship_calls_its_unit) {
    char seen[128];
    zftFix_t fix;
    zft_begin(&fix, &(float){ 800.0f }, 1);
    fix.zep->aiflags &= ~AI_FLYING;
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    zft_step();
    zlo_events(fix.zep, seen, sizeof(seen));
    T_STREQ(seen, "load ");
    zlo_events(fix.foot[0], seen, sizeof(seen));
    T_STREQ(seen, "smart board ");
    T_EQ(G_GetCurrentOrderId(fix.foot[0]), G_OrderId("board"));
    float const x = fix.foot[0]->s.origin2.x;
    zlo_flush();
    zft_until_aboard(fix.foot[0]);
    T_ASSERT(S_CargoTransportForUnit(fix.foot[0]) == fix.zep);
    T_FEQ(fix.foot[0]->s.origin2.x, x, 0.01f);
    zlo_events(fix.foot[0], seen, sizeof(seen));
    T_STREQ(seen, "undefend ");
    zft_step(), zft_step();
    T_EQ(G_GetCurrentOrderId(fix.zep), 0u);
    zft_end(&fix);
}

#define ZFT_CELLS 128 // pathing cells a side, 32 world units each
#define ZFT_EDGE 2048.0f // world units from the middle of the map, where the ship is, to its edges

/* A slanted shore east of a ship at the origin: sea where x < 400 + y / 2, land beyond. Past x 700 the land is a lane
 * along the x axis, one unit wide. */
static void zft_shore(zftFix_t *fix, float const *x, uint32_t count) {
    static uint8_t cells[ZFT_CELLS * ZFT_CELLS];
    static UnitData_t floats;
    zft_begin(fix, x, count);
    FOR_LOOP(cy, ZFT_CELLS) FOR_LOOP(cx, ZFT_CELLS) {
        float const wx = cx * 32.0f - ZFT_EDGE, wy = cy * 32.0f - ZFT_EDGE;
        bool const sea = wx < 400.0f + wy / 2, rock = wx >= 700.0f && (wy < -48.0f || wy >= 48.0f);
        cells[cy * ZFT_CELLS + cx] = (sea || rock ? CM_PATHING_UNWALKABLE : 0) | (sea ? 0 : CM_PATHING_UNSWIMMABLE);
    }
    CM_SetupTestPathmap(ZFT_CELLS, ZFT_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -ZFT_EDGE, -ZFT_EDGE }, .max = { ZFT_EDGE, ZFT_EDGE }));
    if (fix->zep->data.UnitData) floats = *fix->zep->data.UnitData;
    floats.moveTypeName = "float";
    fix->zep->data.UnitData = &floats;
    fix->zep->aiflags &= ~AI_FLYING;
    fix->zep->s.model = 1; /* without a model they would pass through each other */
    FOR_LOOP(i, count) fix->foot[i]->s.model = 1;
}

/* A ship sailed along the beach for good: its route ended where it did not fit, and it never was there. */
TEST(wc3_transport_fetch, a_ship_lies_still_at_a_slanted_shore) {
    zftFix_t fix;
    zft_shore(&fix, &(float){ 900.0f }, 1);
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    zft_until_aboard(fix.foot[0]);
    T_ASSERT(S_CargoTransportForUnit(fix.foot[0]) == fix.zep);
    zft_end(&fix);
}

/* Where the ship comes to lie lies another one: this one takes its unit in from beside it. */
TEST(wc3_transport_fetch, a_ship_lies_beside_one_in_its_berth) {
    zftFix_t fix;
    vec2_t berth;
    zft_shore(&fix, &(float){ 900.0f }, 1);
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    zft_until_aboard(fix.foot[0]);
    berth = fix.zep->s.origin2;
    zft_end(&fix);

    zft_shore(&fix, &(float){ 900.0f }, 1);
    edict_t *const other = zlo_zeppelin();
    other->data.UnitData = fix.zep->data.UnitData;
    other->aiflags &= ~AI_FLYING;
    other->s.model = 1;
    other->s.origin2 = berth;
    gi.LinkEntity(other);
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    zft_until_aboard(fix.foot[0]);
    T_ASSERT(S_CargoTransportForUnit(fix.foot[0]) == fix.zep);
    zft_end(&fix);
}

/* The unit the ship called first stands in the lane behind one that waits. It gave up and stayed ashore. */
TEST(wc3_transport_fetch, a_called_unit_behind_another_waits_again) {
    zftFix_t fix;
    zft_shore(&fix, (float[]){ 860.0f, 780.0f }, 2);
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    zft_step();
    T_EQ(G_GetCurrentOrderId(fix.foot[0]), G_OrderId("board"));
    game.constants.followRange = 2000.0f; /* the other one waits where it is */
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[1], "smart", fix.zep, false, 0));
    FOR_LOOP(i, 2) zft_until_aboard(fix.foot[i]);
    T_EQ(S_CargoSeatsTaken(fix.zep), 2u);
    zft_end(&fix);
}

/* The wait rides a save: its thinker, the unit's order and the Zeppelin's way to it. */
TEST(wc3_transport_fetch, a_save_keeps_the_wait) {
    char path[256];
    zftFix_t fix;
    zft_begin(&fix, (float[]){ 900.0f, -600.0f }, 2);
    snprintf(path, sizeof(path), "%s", Test_TempPath("wc3-transport-fetch.sav"));
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[0], "smart", fix.zep, false, 0));
    T_ASSERT(G_IssueUnitTargetOrder(fix.foot[1], "smart", fix.zep, false, 0));
    zft_step();
    T_ASSERT(WriteGame(path));
    UnitAbilities_t const *const hold = fix.zep->data.UnitAbilities;
    zft_until_aboard(fix.foot[0]);
    T_ASSERT(ReadGame(path));
    remove(path);
    fix.zep->data.UnitAbilities = hold; /* the fixture's own, which no table has */
    T_ASSERT(!S_CargoTransportForUnit(fix.foot[0]) && !S_CargoTransportForUnit(fix.foot[1]));
    zft_until_aboard(fix.foot[0]);
    T_EQ(S_CargoSeatsTaken(fix.zep), 2u);
    zft_end(&fix);
}
/* A hold's target list was read as a spell's, so a Dryad (ACmi) walked up to the ship and stayed ashore. A map's own hold
 * keeps the base code alone. */
TEST(wc3_transport_fetch, a_spell_immune_unit_goes_aboard) {
    static UnitAbilities_t const immune = { .abilList = "ACmi" }, custom = { .abilList = "A00S,Aloa,Adro" };
    static cstring_t const orders[] = { "smart", "board", "load" };
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y2;X1;K\"A00S\"\nC;Y2;X2;K\"Acar\"\nC;Y2;X3;K\"ground,friend,vuln,invu\"\nC;Y2;X4;K160\nC;Y2;X5;K8\n"
        "C;Y3;X1;K\"Aloa\"\nC;Y3;X2;K\"Aloa\"\nC;Y3;X3;K\"ground,friend,invu,vuln\"\nC;Y3;X4;K80\nC;Y3;X5;K0\n"
        "C;Y4;X1;K\"Adro\"\nC;Y4;X2;K\"Adro\"\nC;Y4;X3;K\"\"\nC;Y4;X4;K80\nC;Y4;X5;K0\nE\n");
    FOR_LOOP(i, 6) {
        zftFix_t fix;
        slkTestData_t *stock = NULL;
        zft_begin(&fix, &(float){ 300.0f }, 1);
        fix.foot[0]->data.UnitAbilities = (UnitAbilities_t *)&immune;
        if (i >= 3) {
            stock = G_SetSLKRows("AbilityData", rows);
            fix.zep->data.UnitAbilities = (UnitAbilities_t *)&custom;
        }
        T_ASSERT(S_UnitSpellImmune(fix.foot[0]));
        edict_t *const sent = i % 3 == 2 ? fix.zep : fix.foot[0], *const to = i % 3 == 2 ? fix.foot[0] : fix.zep;
        T_ASSERT(G_IssueUnitTargetOrder(sent, orders[i % 3], to, false, 0));
        zft_until_aboard(fix.foot[0]);
        T_EQ(S_CargoTransportForUnit(fix.foot[0]), fix.zep);
        if (stock) G_SetSLKRows("AbilityData", stock);
        zft_end(&fix);
    }
    free_slk_rows(rows);
}

#endif
