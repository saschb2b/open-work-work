#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* #1764: 1.29.2 takes a script's battlestations and standdown orders on an Orc Burrow
 * (tools/parity/probes/burrow-stations.j). IssueImmediateOrder(burrow, "battlestations") returned true and the Burrow
 * read 852099; inside the call each Peon near it fired a stop (851972) and a board (852043) target order on the Burrow,
 * read board as its current order and ran in. standdown returned true, fired two stops for each Peon and emptied the
 * Burrow on the next tick. The engine refused both: the abilities answered only the command card's button. */

static char const bso_slk[] =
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

typedef struct { slkTestData_t *rows, *old; edict_t *burrow, *peons[3]; } bsoWorld_t;

/* Player 0's finished Burrow at the origin and three idle Peons 300 to 500 away. */
static bsoWorld_t bso_begin(void) {
    static UnitAbilities_t const abilities = { .abilList = "Abun,Abtl,Astd" };
    static UnitWeapons_t const weapons = { .castBackSwing = 0.51f }; /* the stock row's; the order lasts as long (#3272) */
    bsoWorld_t w = { parse_slk_string(bso_slk) };

    w.old = G_SetSLKRows("AbilityData", w.rows);
    reset_entities();
    setup_test_world();
    w.burrow = alloc_test_unit(MAKEFOURCC('o', 't', 'r', 'b'), 0.0f, 0.0f);
    w.burrow->data.UnitAbilities = &abilities, w.burrow->data.UnitWeapons = &weapons;
    w.burrow->s.player = 0;
    w.burrow->stand = unit_stand;
    w.burrow->svflags |= SVF_MONSTER;
    w.burrow->health.value = w.burrow->health.max_value = 600.0f;
    FOR_LOOP(i, 3) {
        edict_t *peon = w.peons[i] = alloc_test_unit(MAKEFOURCC('o', 'p', 'e', 'o'), 300.0f + 100.0f * i, 0.0f);
        peon->s.player = 0, peon->targtype = TARG_GROUND, peon->stand = unit_stand, peon->svflags |= SVF_MONSTER;
        peon->movetype = MOVETYPE_STEP, peon->unitinfo.MoveSpeed = 270;
        peon->health.value = peon->health.max_value = 250.0f;
        unit_stand(peon);
    }
    level.events.read = level.events.write;
    return w;
}

static void bso_end(bsoWorld_t *w) { G_SetSLKRows("AbilityData", w->old), free_slk_rows(w->rows); }

#include "t_burrow_exit.inc"
#include "t_burrow_lane.inc"

/* How many queued events of `type` carry `value` (an order id); empties the queue. */
static uint32_t bso_events(uint32_t type, uint32_t value) {
    uint32_t count = 0;
    for (uint32_t i = level.events.read; i < level.events.write; i++)
        count += G_QueuedEvent(i)->type == type && (uint32_t)G_QueuedEvent(i)->value == value;
    return count;
}

TEST(wc3_burrow_script_orders, battlestations_calls_the_peons_in) {
    bsoWorld_t w = bso_begin();

    T_ASSERT(unit_issueimmediateorder(w.burrow, "battlestations"));
    T_EQ(G_GetCurrentOrderId(w.burrow), G_OrderId("battlestations"));
    T_EQ(bso_events(EVENT_PLAYER_UNIT_ISSUED_ORDER, G_OrderId("stop")), 3u);
    T_EQ(bso_events(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, G_OrderId("board")), 3u);
    FOR_LOOP(i, 3) {
        T_EQ(G_GetCurrentOrderId(w.peons[i]), G_OrderId("board"));
        T_EQ(G_GetIssuedOrderTarget(w.peons[i]), w.burrow);
        T_EQ(w.peons[i]->currentmove ? w.peons[i]->currentmove->proc : NULL, CAbilityBattlestations);
    }
    bso_end(&w);
}

TEST(wc3_burrow_script_orders, standdown_lets_the_peons_out) {
    bsoWorld_t w = bso_begin();

    FOR_LOOP(i, 3) {
        w.peons[i]->s.origin2 = (vec2_t){ 32.0f, 0.0f }; /* in loading range */
        T_ASSERT(S_CargoTryLoad(w.burrow, w.peons[i]));
    }
    level.events.read = level.events.write;
    T_ASSERT(unit_issueimmediateorder(w.burrow, "standdown"));
    T_EQ(G_GetCargo(w.burrow) ? G_GetCargo(w.burrow)->count : 99u, 0u);
    T_EQ(bso_events(EVENT_PLAYER_UNIT_ISSUED_ORDER, G_OrderId("stop")), 6u);
    bso_end(&w);
}
#endif
