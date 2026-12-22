#ifdef BZ_TESTS

/* Destroyer Form's order and the ones of the Destroyer's orb (#3323). 1.29.2, measured with
 * tools/parity/probes/destroyer-form-orders.j: `avengerform` turns the Obsidian Statue at the order, takes the cost
 * then, and stays its current order for the ability's Dur, 1.1 s; an order given meanwhile waits. 1.0 s in, the
 * Destroyer issues `flamingattack`, the on order of its Orb of Annihilation, and the form's end raises ENDCAST without a
 * FINISH. The two abilities' profiles name `sphinxform`, which 1.29.2 has no such order of, and none for the orb: ours
 * refused `avengerform` and the orb's orders, and raised order events with the id 0. */

#include "t_utils.h"
#include "../skills/s_skills.h"

#define DFO_STATUE MAKEFOURCC('u', 'o', 'b', 's')
#define DFO_DESTROYER MAKEFOURCC('u', 'b', 's', 'p')
#define DFO_FORM MAKEFOURCC('A', 'a', 'v', 'e')
#define DFO_ORB MAKEFOURCC('A', 'f', 'a', 'k')
#define DFO_START 1000u // milliseconds; level.time when every test orders
#define DFO_ORB_FRAME 10u // frames; the orb's order comes 1.0 s after the form's
#define DFO_END_FRAME 11u // frames; the form's Dur, 1.1 s
#define DFO_RISEN_FRAME 15u // frames; the 0.48 s to the clip's break and the 1 s of the rise
#define DFO_HEIGHT 240.0f // world units; the Destroyer's moveHeight
#define DFO_GOLD 1000u // the player's gold and lumber
#define DFO_TABLES 5 // the SLK tables a form reads, each with its fixture text

/* Destroyer Form and Orb of Annihilation as 1.29.2's rows have them. */
static char const dfo_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Dur1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataC1\"\nC;X8;K\"UnitID1\"\nC;X9;K\"Rng1\"\nC;X10;K\"targs1\"\n"
    "C;X1;Y2;K\"Aave\"\nC;X2;K\"Aave\"\nC;X3;K1\nC;X4;K0\nC;X5;K1.1\nC;X6;K\"uobs\"\nC;X7;K1\nC;X8;K\"ubsp\"\n"
    "C;X1;Y3;K\"Afak\"\nC;X2;K\"Afak\"\nC;X3;K1\nC;X4;K25\nC;X5;K0\nC;X6;K25\nC;X9;K450\n"
    "C;X10;K\"ground,air,enemy,neutral\"\nE\n";
/* Both types have one model, as in the game; this one's Morph clip lasts 1 s. */
static char const dfo_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"uobs\"\nC;Y2;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\n"
    "C;Y3;X1;K\"ubsp\"\nC;Y3;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nE\n";
static char const dfo_unit_data[] =
    "ID;PWXL;N;EBB;Y3;X4\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"moveHeight\"\n"
    "C;Y2;X1;K\"uobs\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K0\n"
    "C;Y3;X1;K\"ubsp\"\nC;Y3;X2;K\"air\"\nC;Y3;X3;K\"fly\"\nC;Y3;X4;K240\nE\n";
static char const dfo_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X6\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\nC;Y1;X4;K\"spd\"\n"
    "C;Y1;X5;K\"goldcost\"\nC;Y1;X6;K\"lumbercost\"\n"
    "C;Y2;X1;K\"uobs\"\nC;Y2;X2;K550\nC;Y2;X3;K600\nC;Y2;X4;K220\nC;Y2;X5;K200\nC;Y2;X6;K35\n"
    "C;Y3;X1;K\"ubsp\"\nC;Y3;X2;K900\nC;Y3;X3;K400\nC;Y3;X4;K320\nC;Y3;X5;K300\nC;Y3;X6;K85\nE\n";
static char const dfo_unit_abilities[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X3;K\"auto\"\n"
    "C;X1;Y2;K\"uobs\"\nC;X2;K\"Aave\"\nC;X3;K\"_\"\n"
    "C;X1;Y3;K\"ubsp\"\nC;X2;K\"Afak,Aave\"\nC;X3;K\"Afak\"\nE\n";
static char const dfo_profile[] = "[Aave]\nOrder=sphinxform\nUnorder=unsphinxform\n"
    "[Afak]\nAnimnames=attack\nArt=BTNOrbOfDeathOn.blp\nUnart=BTNOrbOfDeathOff.blp\nButtonpos=1,2\nTip=Orb of Annihilation\n";
static char const *const dfo_tables[DFO_TABLES] = { "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities" };

/* The rows in place of the shared fixture's, and the unit under test, given `from` events before its order. */
typedef struct {
    slkTestData_t *rows[DFO_TABLES], *old[DFO_TABLES];
    uint32_t gold, lumber;
    edict_t *unit;
    uint32_t from;
} dfoFix_t;

static void dfo_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* A living unit of `type` of the first player at `x`. */
static edict_t *dfo_unit(uint32_t type, float x) {
    edict_t *unit = alloc_test_unit(type, x, 0);
    G_BindEntityData(unit);
    unit->spawn_time = G_Time(); unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 300.0f; unit_stand(unit);
    unit->health.value = unit->health.max_value = 550;
    unit->mana.value = unit->mana.max_value = 400;
    return unit;
}

/* A unit of `type` of the first player, who has 1000 gold and lumber. */
static void dfo_begin(dfoFix_t *fix, uint32_t type) {
    char const *const texts[DFO_TABLES] = {
        dfo_abilities, dfo_unit_ui, dfo_unit_data, dfo_unit_balance, dfo_unit_abilities
    };
    uint32_t *const stats = game.clients[0].ps.stats;

    reset_entities(); setup_test_world(); level.time = DFO_START;
    FOR_LOOP(i, DFO_TABLES)
        fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(dfo_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(dfo_profile));
    game.clients[0].ps.number = 0;
    fix->gold = stats[PLAYERSTATE_RESOURCE_GOLD], fix->lumber = stats[PLAYERSTATE_RESOURCE_LUMBER];
    stats[PLAYERSTATE_RESOURCE_GOLD] = stats[PLAYERSTATE_RESOURCE_LUMBER] = DFO_GOLD;
    fix->unit = dfo_unit(type, 0);
    fix->from = level.events.write;
}

static void dfo_end(dfoFix_t *fix) {
    uint32_t *const stats = game.clients[0].ps.stats;
    stats[PLAYERSTATE_RESOURCE_GOLD] = fix->gold, stats[PLAYERSTATE_RESOURCE_LUMBER] = fix->lumber;
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, DFO_TABLES) G_SetSLKRows(dfo_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* How many events of `type` with `value` (an order's id, a spell's rawcode) the unit raised since its order. */
static uint32_t dfo_count(dfoFix_t const *fix, EVENTTYPE type, uint32_t value) {
    uint32_t n = 0;
    for (uint32_t i = fix->from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->edict == fix->unit && evt->type == type && (uint32_t)evt->value == value;
    }
    return n;
}

/* The order events of any id, so an order of no name (0) is seen too. */
static uint32_t dfo_orders(dfoFix_t const *fix) {
    uint32_t n = 0;
    for (uint32_t i = fix->from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->edict == fix->unit && (evt->type == EVENT_PLAYER_UNIT_ISSUED_ORDER ||
            evt->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER || evt->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER);
    }
    return n;
}

/* The statue is a Destroyer inside the order, whose name stays its current order for 1.1 s. */
TEST(wc3_destroyer_form_orders, avengerform_turns_the_statue_and_holds_its_order) {
    uint32_t const *const stats = game.clients[0].ps.stats;
    uint32_t const form = G_OrderId("avengerform"), orb = G_OrderId("flamingattack");
    dfoFix_t fix;
    dfo_begin(&fix, DFO_STATUE);

    T_ASSERT(unit_issueimmediateorder(fix.unit, "avengerform"));
    T_EQ(fix.unit->class_id, DFO_DESTROYER);
    T_EQ(stats[PLAYERSTATE_RESOURCE_GOLD], DFO_GOLD - 100);
    T_EQ(stats[PLAYERSTATE_RESOURCE_LUMBER], DFO_GOLD - 50);
    T_FEQ(fix.unit->mana.value, 0, 0.001f);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_ISSUED_ORDER, form), 1u);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_SPELL_EFFECT, DFO_FORM), 1u);
    T_EQ(dfo_orders(&fix), 1u); /* the orb's comes later */
    T_ASSERT(G_UnitAutocastIsOn(fix.unit, DFO_ORB));

    dfo_run(DFO_ORB_FRAME - 1);
    T_EQ(dfo_orders(&fix), 1u);
    dfo_run(1);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_ISSUED_ORDER, orb), 1u);
    T_EQ(dfo_orders(&fix), 2u);
    T_EQ(G_GetCurrentOrderId(fix.unit), form); /* which the orb's order does not end */
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_SPELL_ENDCAST, DFO_FORM), 0u);

    dfo_run(DFO_END_FRAME - DFO_ORB_FRAME);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_SPELL_ENDCAST, DFO_FORM), 1u);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_SPELL_FINISH, DFO_FORM), 0u);
    T_EQ(G_GetCurrentOrderId(fix.unit), 0u);
    dfo_run(DFO_ORB_FRAME);
    T_EQ(dfo_orders(&fix), 2u);
    dfo_end(&fix);
}

/* A move 0.5 s into the form is taken, and issued and carried out with its ENDCAST. */
TEST(wc3_destroyer_form_orders, a_move_during_the_form_waits_for_its_end) {
    vec2_t const at = { 600.0f, 0 };
    uint32_t const move = G_OrderId("move");
    dfoFix_t fix;
    dfo_begin(&fix, DFO_STATUE);

    T_ASSERT(unit_issueimmediateorder(fix.unit, "avengerform"));
    dfo_run(5);
    T_ASSERT(unit_issueorder(fix.unit, "move", &at));
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "avengerform")); /* a second one is refused */
    dfo_run(DFO_END_FRAME - 5 - 1);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, move), 0u);
    T_EQ(G_GetCurrentOrderId(fix.unit), G_OrderId("avengerform"));
    T_ASSERT(!G_UnitIsMoving(fix.unit));
    dfo_run(1);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_SPELL_ENDCAST, DFO_FORM), 1u);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, move), 1u);
    T_EQ(G_GetCurrentOrderId(fix.unit), move);
    T_ASSERT(G_UnitIsMoving(fix.unit));
    dfo_end(&fix);
}

/* The Destroyer rises to its 240 during the 1 s (DataC) after the clip breaks the statue off, whatever it does then
 * (input-destroyer-rise.j): with a move from the form's end on ours stayed on the ground and in the statue's shape. A
 * script reads the whole height from the order on, as 1.29.2's did. */
TEST(wc3_destroyer_form_orders, the_rise_goes_on_under_a_move) {
    vec2_t const at = { 600.0f, 0 };
    dfoFix_t fix;
    dfo_begin(&fix, DFO_STATUE);

    T_ASSERT(unit_issueimmediateorder(fix.unit, "avengerform"));
    T_ASSERT(G_AnimationHasPrimary(fix.unit->animation, "morph"));
    T_STREQ(fix.unit->animation_props, "alternate"); /* for whatever clip comes next */
    T_FEQ(fix.unit->unitinfo.FlyHeight, 0, 0.001f);
    T_FEQ(S_UnitFlyHeight(fix.unit), DFO_HEIGHT, 0.001f);
    T_ASSERT(unit_issueorder(fix.unit, "move", &at));
    dfo_run(4); /* the statue breaks off 0.48 s into this clip */
    T_FEQ(fix.unit->unitinfo.FlyHeight, 0, 0.001f);
    dfo_run(DFO_END_FRAME - 4);
    T_ASSERT(G_UnitIsMoving(fix.unit));
    T_ASSERT(!G_AnimationHasPrimary(fix.unit->animation, "morph"));
    float const height = fix.unit->unitinfo.FlyHeight;
    T_ASSERT(height > 0.0f && height < DFO_HEIGHT);
    dfo_run(DFO_RISEN_FRAME - DFO_END_FRAME);
    T_ASSERT(G_UnitIsMoving(fix.unit));
    T_STREQ(fix.unit->animation_props, "alternate");
    T_FEQ(fix.unit->unitinfo.FlyHeight, DFO_HEIGHT, 0.001f);
    T_FEQ(S_UnitFlyHeight(fix.unit), DFO_HEIGHT, 0.001f);
    dfo_end(&fix);
}

/* One click turns every selected statue (input-destroyer-rise.j); ours turned the first alone. */
TEST(wc3_destroyer_form_orders, a_click_turns_every_selected_statue) {
    abilityitem_t const item = S_AbilityItem(DFO_FORM);
    dfoFix_t fix;
    dfo_begin(&fix, DFO_STATUE);
    edict_t *mate = dfo_unit(DFO_STATUE, 200.0f);
    g_edicts[0].inuse = true, g_edicts[0].client = game.clients;
    game.clients->connected = true;
    G_SelectEntity(game.clients, fix.unit);
    G_SelectEntity(game.clients, mate);
    game.clients->menu.ability_code = DFO_FORM;

    T_ASSERT(S_AbilityMessage(fix.unit, A_COMMAND, &MAKE(abilityCall_t, .item = &item, .entity = &g_edicts[0])));
    T_EQ(fix.unit->class_id, DFO_DESTROYER);
    T_EQ(mate->class_id, DFO_DESTROYER);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], DFO_GOLD - 200);
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_ISSUED_ORDER, G_OrderId("avengerform")), 1u);
    dfo_end(&fix);
}

/* 1.29.2 has no order `sphinxform`, no way back, and no Destroyer Form for a Destroyer; none of them raises an event. */
TEST(wc3_destroyer_form_orders, other_orders_of_the_form_are_refused) {
    dfoFix_t fix;
    dfo_begin(&fix, DFO_STATUE);
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "sphinxform"));
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "unavengerform"));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10;
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "avengerform")); /* the player cannot pay */
    T_EQ(fix.unit->class_id, DFO_STATUE);
    T_EQ(dfo_orders(&fix), 0u);
    dfo_end(&fix);

    dfo_begin(&fix, DFO_DESTROYER);
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "unavengerform"));
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "avengerform"));
    T_EQ(dfo_orders(&fix), 0u);
    dfo_end(&fix);
}

/* The orb's autocast goes on and off by its orders, and one that changes nothing is refused. */
TEST(wc3_destroyer_form_orders, the_orbs_orders_switch_its_autocast) {
    dfoFix_t fix;
    dfo_begin(&fix, DFO_DESTROYER);
    G_ApplyDefaultAutocast(fix.unit); /* as the unit is made: its on order, not carried out */
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_ISSUED_ORDER, G_OrderId("flamingattack")), 1u);
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "flamingattack"));
    T_ASSERT(unit_issueimmediateorder(fix.unit, "unflamingattack"));
    T_ASSERT(!G_UnitAutocastIsOn(fix.unit, DFO_ORB));
    T_EQ(dfo_count(&fix, EVENT_PLAYER_UNIT_ISSUED_ORDER, G_OrderId("unflamingattack")), 1u);
    T_ASSERT(unit_issueimmediateorder(fix.unit, "flamingattack"));
    T_ASSERT(G_UnitAutocastIsOn(fix.unit, DFO_ORB));
    T_EQ(dfo_orders(&fix), 3u);
    T_STREQ(S_ArrowTargetOrder(DFO_ORB), "flamingattacktarg"); /* the orb's one shot at a target */
    dfo_end(&fix);
}

/* A new Destroyer has no mana, and 1.29.2 shows its orb's button blue with the autocast on (input-destroyer-rise.j):
 * the click is a shot that costs mana, not a switch's off. Ours took the autocast for a switch that is on. */
TEST(wc3_destroyer_form_orders, the_orbs_button_is_blue_without_mana) {
    dfoFix_t fix;
    gameCommandButton_t button = { 0 };
    dfo_begin(&fix, DFO_DESTROYER);
    G_ApplyDefaultAutocast(fix.unit);
    T_ASSERT(G_BuildCommandButton(fix.unit, "Afak", false, 0, &button));
    T_ASSERT(button.alternate_active && !button.mana_dimmed);
    fix.unit->mana.value = 0;
    T_ASSERT(G_BuildCommandButton(fix.unit, "Afak", false, 0, &button));
    T_ASSERT(button.alternate_active && button.mana_dimmed);
    T_ASSERT(!button.toggled); /* the card watches the mana of buttons without it */
    dfo_end(&fix);
}

#endif
