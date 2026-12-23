#ifdef BZ_TESTS
/* #3064: what a script hears of an item used on a unit, and of one ordered without the unit it needs. 1.29.2, measured
 * with tools/parity/probes/stock-items.j and -3: the slot's order, CHANNEL, CAST, EFFECT, FINISH and ENDCAST with the
 * charge still there, the two use events last with the charge gone and the item in its slot, all under the slot's order.
 * An order from the EFFECT trigger ends the use there: no effect, the charge kept. Ours raised the use events before
 * FINISH with no order, and healed all the same.
 * The script logs every event of the hero as a letter and what it reads: o the slot's order without a target and t with
 * one, S another order, p a point order, c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST, U the player's and V the
 * unit's use event; then the current order (u the slot's, m move, s stop, 0 none), the salve's charges (- when it is not
 * in slot one) and H once the friend is healing, else h. The native's answer and the state after it end the log. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

/* The Healing Salve heals over its status, BIrg; a Clarity Potion's ability asks for nobody. */
static char const iau_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"item\"\nC;X5;K\"targs1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"DataE1\"\nC;X11;K\"Dur1\"\nC;X12;K\"HeroDur1\"\n"
    "C;X13;K\"BuffID1\"\nC;X14;K\"Cool1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"_\"\nC;X7;K6\nC;X8;K1\nC;X9;K1\nC;X10;K1\n"
    "C;Y3;X1;K\"AIrl\"\nC;X2;K\"AIrl\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"air,ground,friend,organic\"\nC;X6;K250\nC;X7;K400\n"
    "C;X11;K45\nC;X12;K45\nC;X13;K\"BIrg\"\nC;X14;K5\nE\n";
static char const iau_item_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"abilList\"\nC;X4;K\"uses\"\nC;X5;K\"usable\"\nC;X6;K\"perishable\"\n"
    "C;X7;K\"cooldownID\"\n"
    "C;Y2;X1;K\"I0sv\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIrl\"\nC;X4;K2\nC;X5;K1\nC;X6;K1\nC;X7;K\"AIrl\"\nE\n";

static char const iau_script[] =
    "globals\n unit a = null\n unit b = null\n item it = null\n string told = \"\"\n string mode = \"\"\nendglobals\n"
    "function state takes nothing returns string\n"
    " local string s = \"?\"\n"
    " if GetUnitCurrentOrder(a) == 0 then\n  set s = \"0\"\n"
    " elseif GetUnitCurrentOrder(a) == 852008 then\n  set s = \"u\"\n"
    " elseif GetUnitCurrentOrder(a) == 851986 then\n  set s = \"m\"\n"
    " elseif GetUnitCurrentOrder(a) == 851972 then\n  set s = \"s\"\n endif\n"
    " if UnitItemInSlot(a, 0) == it then\n  set s = s + I2S(GetItemCharges(it))\n else\n  set s = s + \"-\"\n endif\n"
    " if GetUnitAbilityLevel(b, 'BIrg') > 0 then\n  return s + \"H\"\n endif\n"
    " return s + \"h\"\n"
    "endfunction\n"
    "function seen takes string e returns nothing\n"
    " local string m = mode\n"
    " if GetTriggerUnit() != a then\n  return\n endif\n"
    " set told = told + \" \" + e + state()\n"
    " if m == \"stop_\" + e then\n  set mode = \"\"\n  call IssueImmediateOrder(a, \"stop\")\n"
    " elseif m == \"move_\" + e then\n  set mode = \"\"\n  call IssuePointOrder(a, \"move\", 900.0, 512.0)\n endif\n"
    "endfunction\n"
    "function on_order takes nothing returns nothing\n"
    " if GetIssuedOrderId() == 852008 then\n  call seen(\"o\")\n else\n  call seen(\"S\")\n endif\n"
    "endfunction\n"
    "function on_target takes nothing returns nothing\n"
    " if GetIssuedOrderId() == 852008 and GetOrderTargetUnit() == b then\n  call seen(\"t\")\n"
    " else\n  call seen(\"T\")\n endif\n"
    "endfunction\n"
    "function on_point takes nothing returns nothing\n call seen(\"p\")\nendfunction\n"
    "function on_use takes nothing returns nothing\n call seen(\"U\")\nendfunction\n"
    "function on_unit_use takes nothing returns nothing\n call seen(\"V\")\nendfunction\n"
    "function on_spell takes nothing returns nothing\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CHANNEL then\n  call seen(\"c\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CAST then\n  call seen(\"s\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_EFFECT then\n  call seen(\"e\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then\n  call seen(\"f\")\n"
    " else\n  call seen(\"n\")\n endif\n"
    "endfunction\n"
    "function answer takes boolean taken returns nothing\n"
    " if taken then\n  set told = told + \" true \" + state()\n else\n  set told = told + \" false \" + state()\n endif\n"
    "endfunction\n"
    "function rub takes nothing returns nothing\n call answer(UnitUseItemTarget(a, it, b))\nendfunction\n"
    "function bare takes nothing returns nothing\n call answer(UnitUseItem(a, it))\nendfunction\n"
    "function walk takes nothing returns nothing\n call IssuePointOrder(a, \"move\", 900.0, 512.0)\nendfunction\n"
    "function stop_e takes nothing returns nothing\n set mode = \"stop_e\"\nendfunction\n"
    "function move_e takes nothing returns nothing\n set mode = \"move_e\"\nendfunction\n"
    "function show takes nothing returns nothing\n call SetPlayerName(Player(0), told)\n set told = \"\"\nendfunction\n"
    "function on takes playerunitevent e, code c returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " set a = CreateUnit(Player(0), 'Hpal', 512.0, 512.0, 0.0)\n"
    " set b = CreateUnit(Player(0), 'hfoo', 640.0, 512.0, 0.0)\n"
    " set it = UnitAddItemById(a, 'I0sv')\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_ORDER, function on_order)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function on_point)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function on_target)\n"
    " call on(EVENT_PLAYER_UNIT_USE_ITEM, function on_use)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CAST, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_EFFECT, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_FINISH, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function on_spell)\n"
    " call TriggerRegisterUnitEvent(t, a, EVENT_UNIT_USE_ITEM)\n"
    " call TriggerAddAction(t, function on_unit_use)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows[2], *old[2]; edict_t *hero; } iauFix_t;
static cstring_t const iau_tables[2] = { "AbilityData", "ItemData" };

/* Player 0's Paladin with a salve of two charges in slot one, looking at a hurt Footman 128 away. */
static void iau_begin(iauFix_t *fix) {
    char const *const text[2] = { iau_ability_slk, iau_item_slk };
    memset(fix, 0, sizeof(*fix));
    reset_test_state(); /* a script of its own for each scene */
    reset_entities();
    setup_test_world();
    level.time = 5000;
    g_edicts[0].client = &game.clients[0], game.clients[0].ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(iau_tables[i], fix->rows[i]);
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass_reforged(iau_script));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *unit = &g_edicts[i];
        if (!unit->inuse || !(unit->svflags & SVF_MONSTER)) continue;
        unit->targtype = TARG_GROUND; /* the fixture's UnitBalance has no targType column, and the salve asks */
        G_SetHealth(unit, unit->health.max_value * 0.5f); /* it refuses a friend at full life */
        if (unit->class_id == MAKEFOURCC('H','p','a','l')) fix->hero = unit;
    }
    T_ASSERT(fix->hero != NULL);
}

static void iau_end(iauFix_t *fix) {
    reset_entities();
    FOR_LOOP(i, 2) G_SetSLKRows(iau_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* Runs the script's function `name`. */
static void iau_do(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_aimed_item_events: %s: %s\n", name, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The log since the last look, without its leading space. */
static cstring_t iau_log(void) {
    iau_do("show");
    return game.clients[0].jass.name + (game.clients[0].jass.name[0] == ' ');
}

TEST(wc3_aimed_item_events, the_charge_goes_after_the_spell_ended) {
    iauFix_t fix;
    iau_begin(&fix);
    iau_do("rub");
    T_STREQ(iau_log(), "tu2h cu2h su2h eu2h fu2H nu2H Uu1H Vu1H true 01H");
    iau_end(&fix);
}

/* He has to turn first, and the order's event ran all the same before the native returned. It came after the call. */
TEST(wc3_aimed_item_events, the_order_is_heard_inside_the_call) {
    iauFix_t fix;
    iau_begin(&fix);
    fix.hero->facing = fix.hero->s.angle = (float)M_PI, fix.hero->unitinfo.TurnSpeed = 0.6f;
    iau_do("rub");
    T_STREQ(iau_log(), "tu2h true u2h");
    iau_end(&fix);
}

TEST(wc3_aimed_item_events, an_order_at_the_effect_ends_the_use) {
    iauFix_t fix;
    iau_begin(&fix);
    iau_do("stop_e");
    iau_do("rub");
    T_STREQ(iau_log(), "tu2h cu2h su2h eu2h nu2h Ss2h true 02h");
    iau_do("move_e");
    iau_do("rub");
    T_STREQ(iau_log(), "tu2h cu2h su2h eu2h nu2h pm2h true m2h");
    iau_end(&fix);
}

/* 1.29.2 takes the order all the same: its event fires, and a walking hero stops with no order. */
TEST(wc3_aimed_item_events, an_order_without_a_target_stops_the_hero) {
    iauFix_t fix;
    iau_begin(&fix);
    iau_do("walk");
    T_STREQ(iau_log(), "pm2h");
    iau_do("bare");
    T_STREQ(iau_log(), "ou2h true 02h");
    T_ASSERT(fix.hero && !G_GetCurrentOrderId(fix.hero));
    iau_end(&fix);
}

/* It refuses it while the item cools down, and he walks on. */
TEST(wc3_aimed_item_events, an_order_during_the_cooldown_is_refused) {
    iauFix_t fix;
    iau_begin(&fix);
    iau_do("rub");
    iau_do("walk");
    iau_log();
    iau_do("bare");
    T_STREQ(iau_log(), "false m1H");
    iau_end(&fix);
}
#endif
