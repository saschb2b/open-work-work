#ifdef BZ_TESTS
/*
 * t_arrow_order_ends.c - an arrow ordered at a unit ends its order at its FINISH (#1457).
 *
 * 1.29.2 ends the order of an arrow ordered at a unit when the arrow's swing cooldown runs out, at its SPELL_FINISH
 * and SPELL_ENDCAST (tools/parity/probes/arrow-cast-range.j): the current order read the arrow's through FINISH and 0
 * after it. A Priestess of the Moon 715 from her Footman, outside her 650 acquisition range, then stood where she
 * shot from; one 250 away hit on, the idle hero picking the Footman up again (arrow-spell-events.j). The engine
 * attacked on under the arrow's order and walked into weapon range. Here the arrow's Rng1 700 lets the archer shoot
 * from 650 away (edge to edge), past its weapon's 600 (RngBuff 250, as stock, keeps it from chasing in the cooldown).
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

#define AOE_EDGE 32.0f // world units; the archer's and the Footman's collision together, center to edge to edge
#define AOE_GAP 650.0f // world units; edge to edge, inside the arrow's 700 and past the weapon's 600
#define AOE_CLOSE 200.0f // world units; edge to edge, inside the weapon's 600 and the archer's acquisition range
#define AOE_FRAMES 30 // frames; 3 s, the 1.5 s cooldown and 1.5 s after it
#define AOE_ACQUIRE 400.0f // world units; the archer's acquisition range, short of AOE_GAP and past AOE_CLOSE

static char const aoe_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Rng1\"\n"
    "C;X1;Y2;K\"AHfa\"\nC;X2;K\"AHfa\"\nC;X3;K1\nC;X4;K7\nC;X5;K20\nC;X6;K\"enemy,ground,organic\"\nC;X7;K700\n"
    "E\n";

static char const aoe_profile[] = "[AHfa]\nOrder=flamingarrows\nUnorder=unflamingarrows\n";

/* The FINISH trigger records the hero's current order; check_order asserts it was still Searing Arrows'. */
static char const aoe_script[] =
    "globals\n"
    "  integer seen = -1\n"
    "endglobals\n"
    "function onFinish takes nothing returns nothing\n"
    "  set seen = GetUnitCurrentOrder(GetTriggerUnit())\n"
    "endfunction\n"
    "function check_order takes nothing returns nothing\n"
    "  call BJassAssert(seen == OrderId(\"flamingarrowstarg\"), \"order at FINISH \" + I2S(seen))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)\n"
    "  call TriggerAddAction(t, function onFinish)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; edict_t *archer, *foe; } aoeWorld_t;

/* Player 0's idle archer with Searing Arrows, facing player 1's paused Footman `gap` away, edge to edge. */
static aoeWorld_t aoe_begin(float gap) {
    static UnitAbilities_t none = { .abilList = "" };
    aoeWorld_t w = { parse_slk_string(aoe_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(aoe_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -(gap + AOE_EDGE) * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f; unit->collision = 16.0f;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 600.0f, .rangeBuffer = 250.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.archer) = unit;
    }
    w.archer->s.angle = -M_PI / 2;
    w.archer->runtime.acquisition_range = AOE_ACQUIRE;
    w.foe->unit_state->attack1.type = ATK_NONE;
    w.foe->health.value = w.foe->health.max_value = 10000;
    w.archer->data.UnitAbilities = &none;
    w.archer->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','f','a'), .level = 1);
    w.archer->mana.value = w.archer->mana.max_value = 500;
    return w;
}

static void aoe_end(aoeWorld_t *w) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* Order the arrow and run AOE_FRAMES frames: the order holds the arrow's id until FINISH and reads 0 from then on. */
static void aoe_run(aoeWorld_t *w) {
    uint32_t const order = G_OrderId("flamingarrowstarg");
    uint32_t seen = level.events.write;
    int finish = -1;
    T_ASSERT(unit_issuetargetorder(w->archer, "flamingarrowstarg", w->foe));
    FOR_LOOP(f, AOE_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type == EVENT_PLAYER_UNIT_SPELL_FINISH && e->edict == w->archer) finish = (int)f;
        }
        T_EQ(G_GetCurrentOrderId(w->archer), finish < 0 ? order : 0);
    }
    T_ASSERT(finish > 0);
}

/* A Footman past the archer's acquisition range: the archer stands where it shot from, never walking in. */
TEST(wc3_arrow_order_ends, the_order_ends_at_finish_and_the_archer_stands) {
    aoeWorld_t w = aoe_begin(AOE_GAP);
    vec2_t const from = w.archer->s.origin2;
    aoe_run(&w);
    T_ASSERT(w.archer->currentmove && w.archer->currentmove->think == ai_stand);
    T_FEQ(Vector2_distance(&w.archer->s.origin2, &from), 0.0f, 0.5f);
    aoe_end(&w);
}

/* A Footman inside it: the idle archer picks it up again by acquisition, under no order. */
TEST(wc3_arrow_order_ends, an_archer_in_acquisition_range_attacks_on_unordered) {
    aoeWorld_t w = aoe_begin(AOE_CLOSE);
    aoe_run(&w);
    T_ASSERT(w.archer->goalentity == w.foe);
    T_ASSERT(w.archer->currentmove && w.archer->currentmove->think != ai_stand);
    aoe_end(&w);
}

/* A game saved between the arrow's swing and its FINISH keeps the order that FINISH is to end. */
TEST(wc3_arrow_order_ends, a_saved_arrow_keeps_the_order_it_ends) {
    cstring_t path = Test_TempPath("arrow-order-ends-save.bin");
    aoeWorld_t w = aoe_begin(AOE_GAP);
    uint32_t const order = G_OrderId("flamingarrowstarg");
    T_ASSERT(unit_issuetargetorder(w.archer, "flamingarrowstarg", w.foe));
    for (int f = 0; f < AOE_FRAMES && !w.archer->unit_state->arrow_cast; f++)
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_EQ(w.archer->unit_state->arrow_order, order);
    T_ASSERT(WriteGame(path));
    w.archer->unit_state->arrow_order = 0;
    T_ASSERT(ReadGame(path));
    T_EQ(w.archer->unit_state->arrow_order, order);
    remove(path);
    aoe_end(&w);
}

/* The FINISH triggers run while the order is still the arrow's, before it ends: 1.29.2 read 852173 there, 0 after. */
TEST(wc3_arrow_order_ends, a_finish_trigger_sees_the_arrows_order) {
    aoeWorld_t w = aoe_begin(AOE_GAP);
    T_ASSERT(run_test_jass_reforged(aoe_script));
    aoe_run(&w);
    jass_callbyname(level.vm, "check_order", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_arrow_order_ends: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    aoe_end(&w);
}
#endif
