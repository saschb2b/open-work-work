#ifdef BZ_TESTS
/*
 * t_creep_target_orders.c - a script's unit-target spell order for a Neutral Hostile creep (#1743).
 *
 * 1.29.2 takes IssueTargetOrder(creep, "slow", footman) for a Neutral Hostile Kobold Geomancer, its target a player's
 * Footman 200 away (tools/parity/probes/unit-creep-spells.j) and as far as 3000 away, where IsUnitVisible(footman,
 * Neutral Hostile) is still true (tools/parity/probes/neutral-fogged-target.j). The four neutral owners have no fog
 * grid, so the order's fog check (#1446) refused every enemy target of a creep.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define CTO_RANGE 450.0f // world units; Rng1, non-stock (600), short of the far Footman so a taken order walks to it
#define CTO_NEAR 200.0f // world units; the probes' near Footman, inside Rng1
#define CTO_FAR 3000.0f // world units; the far Footman, past any creep's sight

/* Creep Slow (ACsw on Aslo), stock-shaped (air,ground,enemy, Bslo) but for its non-stock Rng1 and Dur1. */
static char const cto_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"DataA1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ACsw\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K50\nC;X5;K450\nC;X6;K\"air,ground,enemy\"\n"
    "C;X7;K15\nC;X8;K10\nC;X9;K0.6\nC;X10;K\"Bslo\"\n"
    "E\n";

static char const cto_profile[] = "[ACsw]\nOrder=slow\n";

typedef struct { slkTestData_t *rows, *old; edict_t *creep, *foe; } ctoWorld_t;

/* A Neutral Hostile creep with Creep Slow and player 0's paused Footman `gap` south of it, the fog computed once. */
static ctoWorld_t cto_begin(float gap) {
    static UnitAbilities_t spells = { .abilList = "ACsw" };
    static UnitData_t const data = { .castPoint = 0.5f }; /* a cast point: a cast over at once ends its order inside the call (#3065) */
    ctoWorld_t w = { parse_slk_string(cto_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(cto_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('n','k','o','g'), 0, -gap * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
        unit->s.player = i ? 0 : PLAYER_NEUTRAL_AGGRESSIVE;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->collision = 16.0f;
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.creep) = unit;
    }
    w.creep->data.UnitAbilities = &spells;
    w.creep->data.UnitData = &data;
    w.creep->mana.value = w.creep->mana.max_value = 500;
    G_PauseUnit(w.foe, true);
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowUpdate();
    return w;
}

static void cto_end(ctoWorld_t *w) {
    G_FowShutdown();
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* Creep Slow at the Footman `gap` away is taken: cast when in range, walked to when not. */
static void cto_order(float gap) {
    ctoWorld_t w = cto_begin(gap);
    T_ASSERT(unit_issuetargetorder(w.creep, "slow", w.foe));
    T_EQ(G_GetCurrentOrderId(w.creep), G_OrderId("slow"));
    if (gap > CTO_RANGE) T_ASSERT(w.creep->goalentity == w.foe);
    cto_end(&w);
}

TEST(wc3_creep_target_orders, creep_slow_at_a_near_enemy_is_taken) {
    cto_order(CTO_NEAR);
}

TEST(wc3_creep_target_orders, creep_slow_at_an_enemy_past_its_sight_is_taken) {
    cto_order(CTO_FAR);
}

#endif
