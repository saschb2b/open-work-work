#ifdef BZ_TESTS
/* t_idle_worker_hit.c -- an idle worker runs from a hit instead of answering it (#3001). The cases are those of
 * tools/parity/probes/idle-worker-hit.j. */
#include "t_utils.h"
#include "guard_terrain.h"
#include "../skills/s_skills.h"

#define IWH_USER 3 // player slot; a user
#define IWH_CPU 2 // player slot; a computer without an AI script
#define IWH_REACH 150.0f // world units; how far off the attacker stands

enum { IWH_STANDS, IWH_FIGHTS, IWH_RUNS };

/* The fixture's Footman has neither size nor weapon range; `worker` gives it the class UnitAddType does. */
static edict_t *iwh_unit(uint32_t owner, float x, bool worker, float range) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    static UnitData_t data;
    edict_t *unit = unit_create(owner, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, x, 0), 0);
    data = *unit->data.UnitData;
    data.canFlee = true;
    unit->data.UnitData = &data;
    unit->data.UnitWeapons = &weapons;
    unit->targtype = TARG_GROUND;
    unit->collision = 16;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = range ? ATK_NORMAL : ATK_NONE, .weapon = WPN_NORMAL,
        .damageBase = 5, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.35f, .damagePoint = 0.5f, .range = range,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    if (worker) unit->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    return unit;
}

static void iwh_setup(void) {
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->players[0].playerType = map->players[IWH_USER].playerType = kPlayerTypeHuman;
    map->players[IWH_CPU].playerType = kPlayerTypeComputer;
    game.clients[IWH_CPU].jass.controller = 1;
    game.clients[IWH_CPU].ps.number = IWH_CPU, game.clients[IWH_USER].ps.number = IWH_USER;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
}

static void iwh_done(void) {
    game.clients[IWH_CPU].jass.controller = 0;
    reset_entities();
    setup_test_world();
}

static void iwh_run(uint32_t ms) {
    FOR_LOOP(i, ms / FRAMETIME) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

/* What the hit made of the unit, and how far its Move order goes. */
static int iwh_did(edict_t const *unit, edict_t const *foe, float *way) {
    vec2_t point;
    if (unit->goalentity == foe && unit->currentmove->proc == CAbilityAttack) return IWH_FIGHTS;
    if (G_GetCurrentOrderId(unit) != G_OrderId("move") || !G_GetIssuedOrderPoint(unit, &point)) return IWH_STANDS;
    *way = point.x - unit->s.origin2.x;
    return fabsf(point.y - unit->s.origin2.y) < 1.0f ? IWH_RUNS : IWH_STANDS;
}

TEST(wc3_idle_worker_hit, it_runs_from_anyone_but_a_worker) {
    static struct {
        uint32_t owner;
        bool worker, by_worker, held;
        float range; // the attacker's; 0 is unarmed
        int does;
        float way; // the Move order's length; a computer's goes by the weapon that hit it
    } const cases[] = {
        { IWH_USER, true, false, false, 90, IWH_RUNS, 300 }, // kinds 1 to 9
        { IWH_USER, true, false, false, 400, IWH_RUNS, 300 },
        { IWH_USER, true, false, false, 0, IWH_RUNS, 300 }, // 27
        { IWH_USER, true, true, false, 90, IWH_FIGHTS }, // 20, 25, 33
        { IWH_USER, false, false, false, 90, IWH_FIGHTS }, // 10, 11, 24
        { IWH_USER, true, false, true, 90, IWH_FIGHTS }, // 28, Hold Position
        { IWH_CPU, true, false, false, 90, IWH_RUNS, 190 }, // 13, 15
        { IWH_CPU, true, false, false, 400, IWH_RUNS, 500 }, // 14
        { IWH_CPU, true, true, false, 90, IWH_FIGHTS }, // 30
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        float way = 0;
        iwh_setup();
        edict_t *unit = iwh_unit(cases[i].owner, 0, cases[i].worker, 90);
        edict_t *foe = iwh_unit(0, -IWH_REACH + (cases[i].held ? 50 : 0), cases[i].by_worker, cases[i].range);
        G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
        iwh_run(FRAMETIME);
        if (cases[i].held) T_ASSERT(unit_issueimmediateorder(unit, "holdposition"));
        T_Damage(unit, foe, 5);
        T_EQ(iwh_did(unit, foe, &way), cases[i].does);
        T_FEQ(way, cases[i].way, 1.0f);
        iwh_done();
    }
}

/* Kinds 1 and 13: the run ends on its point, the computer's with 851974 and without a way back. Kind 16: a hit on the
 * run changes nothing. */
TEST(wc3_idle_worker_hit, the_run_ends_where_it_was_aimed) {
    for (uint32_t owner = IWH_CPU; owner <= IWH_USER; owner++) {
        iwh_setup();
        edict_t *unit = iwh_unit(owner, 0, true, 90), *foe = iwh_unit(0, -IWH_REACH, false, 90);
        G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
        iwh_run(FRAMETIME);
        T_Damage(unit, foe, 5);
        iwh_run(400);
        uint32_t const from = level.events.write;
        T_Damage(unit, foe, 5);
        iwh_run(3000);
        uint32_t nameless = 0, others = 0;
        for (uint32_t i = from; i < level.events.write; i++) {
            gameEvent_t const *event = G_QueuedEvent(i);
            if (event->edict != unit) continue;
            if (event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && event->value == 851974) nameless++;
            else if (event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER || event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER) others++;
        }
        T_EQ(nameless, owner == IWH_CPU ? 1u : 0u);
        T_EQ(others, 0u);
        T_FEQ(unit->s.origin2.x, owner == IWH_CPU ? 190 : 300, 20);
        T_EQ(G_GetCurrentOrderId(unit), 0u);
        T_FEQ(foe->health.value, foe->health.max_value, 0.01f);
        iwh_done();
    }
}

/* Kind 32: hit from out of sight it stands. It used to walk 1300 to strike back. */
TEST(wc3_idle_worker_hit, an_unseen_attacker_moves_nobody) {
    float way = 0;
    iwh_setup();
    edict_t *unit = iwh_unit(IWH_USER, 0, true, 90), *foe = iwh_unit(0, -1800, false, 90);
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = 800;
    foe->runtime.sight_radius.day = foe->runtime.sight_radius.night = 0;
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    iwh_run(FRAMETIME);
    G_FowInit();
    G_FowConnectPlayer(IWH_USER);
    G_FowUpdate();
    T_ASSERT(!G_FowPlayerCanHoverEntity(IWH_USER, foe));
    T_Damage(unit, foe, 5);
    T_EQ(iwh_did(unit, foe, &way), IWH_STANDS);
    G_FowShutdown();
    iwh_done();
}
#endif
