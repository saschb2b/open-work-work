#ifdef BZ_TESTS
/*
 * t_group_route.c -- a group sent far off sets out together, and each of it still gets to its own place (#3397,
 * docs/games/warcraft-3/formation-movement.md#setting-out).
 *
 * Measured in 1.29.2 with tools/parity/probes/group-route.j on (4)LostTemple: twelve Footmen on one order to the next
 * start location had all walked 30 after 1.3 s (a captain's AImove), 1.2 (move) and 1.7 (attack). In ours each member
 * waited for a route field of its own, one after the other: 10.6, 10.2 and 5.5 s. A player's attack-move and a leg
 * queued behind Shift had the same wait.
 */
#include "t_utils.h"

#define GRT_CELLS 512 // pathmap cells per side, (4)LostTemple's; 16384 world units
#define GRT_MEN 12 // Footmen; one order takes twelve
#define GRT_START -3000.0f // world x of the group's middle
#define GRT_TICKS 80 // ticks of 100 ms; ours' last one set out after 5 to 10 s
#define GRT_BOUND 0.5f // seconds later than 1.29.2's last one that ours may be
#define GRT_STEP 0.5f // world units per tick; a Footman that moves less stands
#define GRT_AT 40.0f // world units from its place at which a Footman has got there; it settles within a body of it

/* One order for the group: a script's by its id, or a player's click by its name. */
typedef struct {
    uint32_t id;
    cstring_t click;
    bool queued; /* behind Shift, after a walk of 300 in sight */
    float last; /* s; when 1.29.2's last one had walked 30. A click's is that of the script's same order */
} grtOrder_t;

static grtOrder_t const grt_orders[] = {
    { .id = 851988, .last = 1.3f }, /* AImove */
    { .id = 851986, .last = 1.2f }, /* move */
    { .id = 851983, .last = 1.7f }, /* attack */
    { .click = "smart", .last = 1.2f },
    { .click = "attack", .last = 1.7f },
    { .click = "move", .queued = true, .last = 1.2f },
    { .click = "attack", .queued = true, .last = 1.7f },
};
static uint8_t grt_cells[GRT_CELLS * GRT_CELLS];

static void grt_wall(box2_t const *wall) {
    float const side = GRT_CELLS * 16.0f;
    FOR_LOOP(row, GRT_CELLS) FOR_LOOP(col, GRT_CELLS) {
        vec2_t const at = { col * 32.0f + 16.0f - side, row * 32.0f + 16.0f - side };
        if (Box2_containsPoint(wall, &at)) grt_cells[row * GRT_CELLS + col] = CM_PATHING_UNWALKABLE;
    }
}

/* Twelve Footmen of player 0, four abreast and 80 apart, west of a wall that is open only far in the north, and with
 * `beyond` as a second wall by the point they are sent to. */
static bool grt_men(edict_t **men, box2_t const *beyond) {
    float const side = GRT_CELLS * 16.0f;
    uint32_t n = 0;
    reset_entities();
    setup_test_world();
    memset(grt_cells, 0, sizeof(grt_cells));
    grt_wall(&MAKE(box2_t, .min = { 0, -side }, .max = { 64, 2000 }));
    if (beyond) grt_wall(beyond);
    CM_SetupTestPathmap(GRT_CELLS, GRT_CELLS, grt_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -side, -side }, .max = { side, side }));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  local integer i = 0\n"
                           "  loop\n"
                           "    exitwhen i == 12\n"
                           "    call CreateUnit(Player(0), 'hfoo', -3080.0 + 80.0 * (i / 4), -120.0 + 80.0 * (i - i / 4 * 4), 0.0)\n"
                           "    set i = i + 1\n"
                           "  endloop\n"
                           "endfunction\n"));
    FILTER_EDICTS(it, it->inuse && it->class_id == MAKEFOURCC('h','f','o','o') && n < GRT_MEN) {
        it->collision = 31.0f, it->unitinfo.MoveSpeed = 270.0f;
        men[n++] = it;
    }
    T_EQ(n, (uint32_t)GRT_MEN);
    return n == GRT_MEN;
}

static void grt_order(grtOrder_t const *order, edict_t **men, vec2_t const *to) {
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    if (order->id) {
        T_ASSERT(S_MoveScriptGroupOrder(men, GRT_MEN, order->id, to) == (order->id != 851988));
        return;
    }
    FOR_LOOP(i, GRT_MEN) G_SelectEntity(clent->client, men[i]);
    if (order->queued) T_ASSERT(S_MovePlayerGroupOrder(clent, &MAKE(vec2_t, GRT_START + 300, 0), order->click));
    clent->client->menu.order_queued = order->queued;
    T_ASSERT(S_MovePlayerGroupOrder(clent, to, order->click));
    clent->client->menu.order_queued = false;
}

static void grt_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Nobody stands longer than until 1.29.2's last one has set out, neither at the start nor where a queued leg begins. */
TEST(wc3_group_route, a_group_sent_far_off_sets_out_together) {
    FOR_LOOP(o, sizeof(grt_orders) / sizeof(*grt_orders)) {
        grtOrder_t const *order = grt_orders + o;
        edict_t *men[GRT_MEN];
        vec2_t last[GRT_MEN];
        int still[GRT_MEN] = { 0 }, longest = 0;
        if (!grt_men(men, NULL)) return;
        grt_order(order, men, &MAKE(vec2_t, 3000, 0));
        FOR_LOOP(i, GRT_MEN) last[i] = men[i]->s.origin2;
        FOR_LOOP(tick, GRT_TICKS) {
            grt_frame();
            FOR_LOOP(i, GRT_MEN) {
                bool const stands = Vector2_distance(&men[i]->s.origin2, &last[i]) < GRT_STEP;
                still[i] = stands ? still[i] + 1 : 0, last[i] = men[i]->s.origin2;
                longest = MAX(longest, still[i]);
            }
        }
        fprintf(stderr, "wc3_group_route %s%s %u: the longest stand %.1f s, 1.29.2 %.1f\n", order->queued ? "queued " : "",
                order->click ? order->click : "order", order->id, longest * FRAMETIME / 1000.0f, order->last);
        T_ASSERT(longest * FRAMETIME / 1000.0f <= order->last + GRT_BOUND);
    }
}

/* The group's route ends at the point it is sent to. The back of the formation is meant to stand behind a wall there: a
 * short one, which those go round at the end, and a long one, whose far side has a way of its own. */
TEST(wc3_group_route, one_whose_place_is_out_of_sight_gets_there_too) {
    static float const ends[] = { 300, 2600 };
    FOR_LOOP(w, sizeof(ends) / sizeof(*ends)) FOR_LOOP(o, 5) {
        edict_t *men[GRT_MEN];
        vec2_t place[GRT_MEN];
        uint32_t behind = 0, there = 0;
        if (!grt_men(men, &MAKE(box2_t, .min = { 1540, -ends[w] }, .max = { 1572, ends[w] }))) return;
        grt_order(grt_orders + o, men, &MAKE(vec2_t, 1500, 0));
        FOR_LOOP(i, GRT_MEN) place[i] = men[i]->goalentity->s.origin2, behind += place[i].x > 1572;
        T_ASSERT(behind > 0 && behind < GRT_MEN);
        for (int tick = 0; tick < 600 && there < GRT_MEN; tick++) {
            grt_frame();
            there = 0;
            FOR_LOOP(i, GRT_MEN) there += Vector2_distance(&men[i]->s.origin2, &place[i]) < GRT_AT;
        }
        fprintf(stderr, "wc3_group_route wall %.0f, order %u: %u of 12 there, %u meant to stand behind it\n", ends[w], o, there,
                behind);
        T_EQ(there, (uint32_t)GRT_MEN);
    }
}

/* Every point order takes a waypoint of a ring of 1024. When other orders have used it up, the one the group's route
 * ended at is another order's: the group walked there. */
TEST(wc3_group_route, a_route_whose_waypoint_went_to_another_order_still_leads_to_the_groups_place) {
    vec2_t const to = { 3000, 0 }, elsewhere = { -3000, -7000 };
    for (uint32_t o = 1; o <= 3; o += 2) {
        edict_t *men[GRT_MEN];
        if (!grt_men(men, NULL)) return;
        grt_order(grt_orders + o, men, &to);
        FOR_LOOP(i, level.waypoints.count - GRT_MEN) Waypoint_add(&elsewhere);
        FOR_LOOP(i, GRT_MEN) T_ASSERT(Vector2_distance(&men[i]->goalentity->s.origin2, &to) < 600);
        FOR_LOOP(tick, 150) grt_frame();
        FOR_LOOP(i, GRT_MEN) T_ASSERT(men[i]->s.origin2.y > 500);
    }
}

/* A save keeps the route of each place (routeCache_t.shared_goal, and its origin for where that one ends). Without them
 * a loaded army would stand until everybody had a field to their own place. */
TEST(wc3_group_route, a_loaded_group_still_goes_by_one_route) {
    cstring_t const filename = Test_TempPath("wc3-save-group-route.bin");
    edict_t *men[GRT_MEN];
    if (!grt_men(men, NULL)) return;
    grt_order(grt_orders, men, &MAKE(vec2_t, 3000, 0));
    FOR_LOOP(tick, 20) grt_frame();
    edict_t const *route = men[0]->goalentity->route->shared_goal;
    T_NOT_NULL(route);
    T_ASSERT(WriteGame(filename));
    FOR_LOOP(i, GRT_MEN) men[i]->goalentity->route->shared_goal = NULL;
    T_ASSERT(ReadGame(filename));
    FOR_LOOP(tick, 20) grt_frame();
    FOR_LOOP(i, GRT_MEN) T_ASSERT(men[i]->goalentity->route->shared_goal == route);
    remove(filename);
}
#endif
