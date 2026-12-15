#ifdef BZ_TESTS
#include "t_utils.h"

/* #2158: tools/parity/probes/burrow-stations.j in 1.29.2. Inside IssueImmediateOrder(burrow, "battlestations") the
 * Burrow's own issued-order event (852099) fired first and each Peon's stop and board after it; standdown (852113) the
 * same, before the Peons' stops. The engine queued the Peons' events first: the Burrow's came after its A_ORDER had run.
 * A Peon boards a Burrow at about 203 from its centre on the axes and (151, 151) or (-143, -143) on the diagonals
 * (wisp-board-range.j): a circle of the hold's range 120 plus the Burrow's collision 72 and the Peon's 16, 208 centre
 * to centre. The engine measured 136 from the 6x6 footprint (225 on the axes), or from the edict's collision, the
 * pathing core, where it had no footprint, so Peons boarded 0.1 to 0.4 s early. */

#define BBO_REACH (120.0f + 72.0f + 16.0f) // world units; Abun's range plus the Burrow's and the Peon's collision
#define BBO_STEP 30.0f // world units; more than a Peon's walk in one 0.1 s think (270 a second)
#define BBO_FRAMES 60 // frames; 6 s, several times the walk from 300

static char const bbo_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Area1\"\n"
    "C;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\nC;X8;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K250\n"
    "C;X5;K120\nC;X6;K4\nC;X7;K0\nC;X8;K\"\"\n"
    "C;X1;Y3;K\"Abtl\"\nC;X2;K\"Abtl\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K2000\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K1\nC;X8;K\"opeo\"\n"
    "C;X1;Y4;K\"Astd\"\nC;X2;K\"Astd\"\nC;X3;K\"\"\nC;X4;K0\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K\"\"\n"
    "E\n";

typedef struct { slkTestData_t *rows, *old; edict_t *burrow, *peon; UnitBalance_t bal; } bboWorld_t;

/* Player 0's finished Burrow at the origin, its edict collision the pathing core's 96 and its authored collision 72,
 * and one idle Peon (collision 16) `x` east of it. */
static void bbo_begin(bboWorld_t *w, float x) {
    static UnitAbilities_t const abilities = { .abilList = "Abun,Abtl,Astd" };
    w->rows = parse_slk_string(bbo_slk);
    w->old = G_SetSLKRows("AbilityData", w->rows);
    reset_entities();
    setup_test_world();
    w->burrow = alloc_test_unit(MAKEFOURCC('o', 't', 'r', 'b'), 0.0f, 0.0f);
    w->burrow->data.UnitAbilities = &abilities;
    w->bal = *w->burrow->data.UnitBalance; w->bal.collision = 72.0f; w->burrow->data.UnitBalance = &w->bal;
    w->burrow->s.player = 0, w->burrow->stand = unit_stand, w->burrow->svflags |= SVF_MONSTER, w->burrow->collision = 96.0f;
    w->burrow->health.value = w->burrow->health.max_value = 600.0f;
    w->peon = alloc_test_unit(MAKEFOURCC('o', 'p', 'e', 'o'), x, 0.0f);
    w->peon->s.player = 0, w->peon->targtype = TARG_GROUND, w->peon->stand = unit_stand, w->peon->svflags |= SVF_MONSTER;
    w->peon->movetype = MOVETYPE_STEP, w->peon->unitinfo.MoveSpeed = 270, w->peon->unitinfo.TurnSpeed = 1.0f;
    w->peon->collision = 16.0f, w->peon->think = monster_think;
    w->peon->health.value = w->peon->health.max_value = 250.0f;
    unit_stand(w->peon);
    gi.LinkEntity(w->burrow), gi.LinkEntity(w->peon);
    level.events.read = level.events.write;
}

static void bbo_end(bboWorld_t *w) { G_SetSLKRows("AbilityData", w->old), free_slk_rows(w->rows); }

#include "t_burrow_reentry.inc"
#include "t_burrow_turn.inc"

/* The Burrow's own issued-order event is the first one queued by its order. */
static void bbo_burrow_event_first(bboWorld_t *w, cstring_t order) {
    gameEvent_t const *first;
    T_ASSERT(level.events.write - level.events.read > 2);
    first = G_QueuedEvent(level.events.read);
    T_ASSERT(first->edict == w->burrow);
    T_EQ(first->type, EVENT_PLAYER_UNIT_ISSUED_ORDER);
    T_EQ((uint32_t)first->value, G_OrderId(order));
}

TEST(wc3_burrow_board_order, the_burrows_event_comes_before_the_peons) {
    bboWorld_t w;
    bbo_begin(&w, 300.0f);
    T_ASSERT(unit_issueimmediateorder(w.burrow, "battlestations"));
    bbo_burrow_event_first(&w, "battlestations");
    w.peon->s.origin2 = (vec2_t){ 150.0f, 0.0f };
    T_ASSERT(S_CargoTryLoad(w.burrow, w.peon));
    level.events.read = level.events.write;
    T_ASSERT(unit_issueimmediateorder(w.burrow, "standdown"));
    bbo_burrow_event_first(&w, "standdown");
    bbo_end(&w);
}

/* A Peon called from 300 walks in and boards on entering the circle, not the footprint's or the core's reach. */
TEST(wc3_burrow_board_order, a_peon_boards_at_the_hold_range_plus_both_collisions) {
    bboWorld_t w;
    float gap = 0.0f;
    bbo_begin(&w, 300.0f);
    T_ASSERT(unit_issueimmediateorder(w.burrow, "battlestations"));
    FOR_LOOP(i, BBO_FRAMES) {
        if (S_CargoTransportForUnit(w.peon)) break;
        gap = Vector2_distance(&w.peon->s.origin2, &w.burrow->s.origin2);
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(S_CargoTransportForUnit(w.peon) == w.burrow);
    T_ASSERT(gap <= BBO_REACH); /* where it stood on the think it boarded */
    T_ASSERT(gap > BBO_REACH - BBO_STEP);
    bbo_end(&w);
}
#endif
