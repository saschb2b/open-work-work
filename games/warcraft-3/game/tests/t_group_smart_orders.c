#ifdef BZ_TESTS

/* A script's orders at a widget, for a group and for one unit (issues #3037, #3041). 1.29.2, measured with
 * tools/parity/probes/group-target-order.j and unlisted-owner.j. A row is the answer, then per unit its current order
 * and its issued event (p point, t target). The engine walked a group's smart to whatever it was aimed at, refused a
 * Move at an item and a Patrol at an enemy or a building, and took an Attack on an invulnerable unit as a target. */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);

/* A Footman who hits the ground only. */
static char const gso_weapons[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"normal\"\nC;Y2;X6;K11\nC;Y2;X7;K90\nC;Y2;X8;K1.35\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\n"
    "C;Y2;X12;K2\nE\n";

static char const gso_data[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\nC;Y1;X5;K\"turnRate\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K60\nC;Y2;X5;K0.6\n"
    "C;Y3;X1;K\"hbar\"\nC;Y3;X2;K\"structure\"\nE\n";
static char const gso_crate[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"DestructableID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"category\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"targType\"\n"
    "C;Y2;X1;K\"B004\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\nC;Y2;X5;K\"debris\"\nE\n";
static struct { cstring_t table, slk; } const gso_tables[] = {
    { "UnitWeapons", gso_weapons },
    { "UnitData", gso_data },
    { "DestructableData", gso_crate },
};

/* gso_row gives `who` (f a Footman, p a Peasant) the order at `kind`, by GroupTargetOrder ("group") or to its first
 * unit by IssueTargetOrder ("unit"), and answers the row. */
static cstring_t const gso_jass =
    "globals\n"
    "  unit array m\n"
    "  string array said\n"
    "  integer n = 0\n"
    "  destructable gso_crate = null\n"
    "endglobals\n"
    "function gso_hear takes string kind returns nothing\n"
    "  local integer i = 0\n"
    "  loop\n"
    "    exitwhen i >= n\n"
    "    if m[i] == GetTriggerUnit() then\n"
    "      set said[i] = said[i] + \" \" + kind + I2S(GetIssuedOrderId())\n"
    "    endif\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "endfunction\n"
    "function gso_point takes nothing returns nothing\n"
    "  call gso_hear(\"p\")\n"
    "endfunction\n"
    "function gso_target takes nothing returns nothing\n"
    "  call gso_hear(\"t\")\n"
    "endfunction\n"
    "function gso_unit takes integer owner, integer id returns unit\n"
    "  return CreateUnit(Player(owner), id, 500.0, 0.0, 180.0)\n"
    "endfunction\n"
    "function gso_aim takes string kind returns widget\n"
    "  local unit u = null\n"
    "  if kind == \"own\" then\n"
    "    return gso_unit(0, 'hfoo')\n"
    "  elseif kind == \"enemy\" then\n"
    "    return gso_unit(1, 'hfoo')\n"
    "  elseif kind == \"unlisted\" then\n"
    "    return gso_unit(6, 'hfoo')\n"
    "  elseif kind == \"passive\" then\n"
    "    return gso_unit(PLAYER_NEUTRAL_PASSIVE, 'hfoo')\n"
    "  elseif kind == \"farm\" then\n"
    "    return gso_unit(0, 'hbar')\n"
    "  elseif kind == \"enemyfarm\" then\n"
    "    return gso_unit(1, 'hbar')\n"
    "  elseif kind == \"mine\" then\n"
    "    set u = gso_unit(PLAYER_NEUTRAL_PASSIVE, 'ngol')\n"
    "    call SetResourceAmount(u, 5000)\n"
    "  elseif kind == \"hurtfarm\" then\n"
    "    set u = gso_unit(0, 'hbar')\n"
    "    call SetWidgetLife(u, 50.0)\n"
    "  elseif kind == \"invufoe\" then\n"
    "    set u = gso_unit(1, 'hfoo')\n"
    "    call SetUnitInvulnerable(u, true)\n"
    "  elseif kind == \"dead\" then\n"
    "    set u = gso_unit(1, 'hfoo')\n"
    "    call KillUnit(u)\n"
    "  elseif kind == \"crate\" then\n"
    "    return CreateDestructable('B004', 500.0, 0.0, 270.0, 1.0, 0)\n"
    "  elseif kind == \"debris\" then\n"
    "    set gso_crate = CreateDestructable('B004', 500.0, 0.0, 270.0, 1.0, 0)\n"
    "    call KillDestructable(gso_crate)\n"
    "    return gso_crate\n"
    "  elseif kind == \"item\" then\n"
    "    return CreateItem('ratf', 500.0, 0.0)\n"
    "  else\n"
    "    return m[0]\n"
    "  endif\n"
    "  return u\n"
    "endfunction\n"
    "function gso_row takes string who, string how, string order, string kind returns string\n"
    "  local group g = CreateGroup()\n"
    "  local widget aim\n"
    "  local boolean ok\n"
    "  local string s = \"F\"\n"
    "  local integer i = 0\n"
    "  set n = StringLength(who)\n"
    "  loop\n"
    "    exitwhen i >= n\n"
    "    if SubString(who, i, i + 1) == \"p\" then\n"
    "      set m[i] = CreateUnit(Player(0), 'hpea', 0.0, 100.0 * i, 0.0)\n"
    "    else\n"
    "      set m[i] = CreateUnit(Player(0), 'hfoo', 0.0, 100.0 * i, 0.0)\n"
    "    endif\n"
    "    set said[i] = \"\"\n"
    "    call GroupAddUnit(g, m[i])\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  set aim = gso_aim(kind)\n"
    "  if how == \"group\" then\n"
    "    set ok = GroupTargetOrder(g, order, aim)\n"
    "  else\n"
    "    set ok = IssueTargetOrder(m[0], order, aim)\n"
    "  endif\n"
    "  if ok then\n"
    "    set s = \"T\"\n"
    "  endif\n"
    "  set i = 0\n"
    "  loop\n"
    "    exitwhen i >= n\n"
    "    set s = s + \" [\" + I2S(GetUnitCurrentOrder(m[i])) + said[i] + \"]\"\n"
    "    call RemoveUnit(m[i])\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  return s\n"
    "endfunction\n"
    "function gso_is takes string who, string how, string order, string kind, string want returns nothing\n"
    "  local string got = gso_row(who, how, order, kind)\n"
    "  call BJassAssert(got == want, how + \" \" + who + \" \" + order + \" \" + kind + \": \" + got + \", 1.29.2 \" + want)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger p = CreateTrigger()\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(p, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(p, function gso_point)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(t, function gso_target)\n"
    "endfunction\n"
    /* A group's smart does only what its unit would do to the target: attack it, gather from it, pick it up. */
    "function group_smart takes nothing returns nothing\n"
    "  call gso_is(\"ff\", \"group\", \"smart\", \"own\", \"F [0] [0]\")\n"
    "  call gso_is(\"ff\", \"group\", \"smart\", \"farm\", \"F [0] [0]\")\n"
    "  call gso_is(\"ff\", \"group\", \"smart\", \"mine\", \"F [0] [0]\")\n"
    "  call gso_is(\"ff\", \"group\", \"smart\", \"passive\", \"F [0] [0]\")\n"
    "  call gso_is(\"ff\", \"group\", \"smart\", \"member\", \"F [0] [0]\")\n"
    "  call gso_is(\"f\", \"group\", \"smart\", \"farm\", \"F [0]\")\n"
    "  call gso_is(\"pp\", \"group\", \"smart\", \"hurtfarm\", \"F [0] [0]\")\n"
    "  call gso_is(\"ff\", \"group\", \"smart\", \"enemy\", \"T [851971 t851971] [851971 t851971]\")\n"
    "  call gso_is(\"ff\", \"group\", \"smart\", \"enemyfarm\", \"T [851971 t851971] [851971 t851971]\")\n"
    "  call gso_is(\"pp\", \"group\", \"smart\", \"mine\", \"T [851971 t851971] [851971 t851971]\")\n"
    "  call gso_is(\"fp\", \"group\", \"smart\", \"mine\", \"T [0] [851971 t851971]\")\n"
    "endfunction\n"
    /* One unit's smart still walks there. */
    "function unit_smart takes nothing returns nothing\n"
    "  call gso_is(\"f\", \"unit\", \"smart\", \"own\", \"T [851971 t851971]\")\n"
    "  call gso_is(\"f\", \"unit\", \"smart\", \"farm\", \"T [851971 t851971]\")\n"
    "  call gso_is(\"f\", \"unit\", \"smart\", \"mine\", \"T [851971 t851971]\")\n"
    "  call gso_is(\"p\", \"unit\", \"smart\", \"hurtfarm\", \"T [851971 t851971]\")\n"
    "endfunction\n"
    /* What an order cannot follow or hit is a point order at its place. */
    "function to_the_place takes nothing returns nothing\n"
    "  call gso_is(\"ff\", \"group\", \"move\", \"item\", \"T [851986 p851986] [851986 p851986]\")\n"
    "  call gso_is(\"f\", \"unit\", \"move\", \"crate\", \"T [851986 t851986]\")\n"
    "  call gso_is(\"f\", \"unit\", \"move\", \"debris\", \"T [851986 p851986]\")\n"
    "  call gso_is(\"f\", \"unit\", \"move\", \"dead\", \"T [851986 p851986]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"member\", \"T [0 p851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"attack\", \"dead\", \"T [851983 p851983]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"dead\", \"T [851991 p851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"smart\", \"dead\", \"F [0]\")\n"
    "  call gso_is(\"f\", \"unit\", \"attack\", \"member\", \"T [851983 p851983]\")\n"
    "  call gso_is(\"ff\", \"group\", \"move\", \"member\", \"T [851986 p851986] [851986 t851986]\")\n"
    "  call gso_is(\"ff\", \"group\", \"move\", \"farm\", \"T [851986 t851986] [851986 t851986]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"enemy\", \"T [851991 p851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"farm\", \"T [851991 p851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"mine\", \"T [851991 p851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"item\", \"T [851991 p851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"own\", \"T [851990 t851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"passive\", \"T [851990 t851990]\")\n"
    "  call gso_is(\"f\", \"unit\", \"attack\", \"mine\", \"T [851983 p851983]\")\n"
    "  call gso_is(\"f\", \"unit\", \"attack\", \"invufoe\", \"T [851983 p851983]\")\n"
    "  call gso_is(\"f\", \"unit\", \"attack\", \"own\", \"T [851983 t851983]\")\n"
    "  call gso_is(\"f\", \"unit\", \"smart\", \"invufoe\", \"F [0]\")\n"
    "endfunction\n"
    /* #3041: player 6 has no slot in the map. Its units are attacked and, once allied, followed like anyone's. */
    "function nobodys_units takes nothing returns nothing\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"unlisted\", \"T [851991 p851990]\")\n"
    "  call gso_is(\"f\", \"group\", \"smart\", \"unlisted\", \"T [851971 t851971]\")\n"
    "  call SetPlayerAlliance(Player(0), Player(6), ALLIANCE_PASSIVE, true)\n"
    "  call gso_is(\"f\", \"unit\", \"smart\", \"unlisted\", \"T [851971 t851971]\")\n"
    "  call gso_is(\"f\", \"unit\", \"move\", \"unlisted\", \"T [851986 t851986]\")\n"
    "  call gso_is(\"f\", \"unit\", \"patrol\", \"unlisted\", \"T [851990 t851990]\")\n"
    "  call gso_is(\"f\", \"group\", \"smart\", \"unlisted\", \"F [0]\")\n"
    "endfunction\n";

static void gso_check(cstring_t fn) {
    slkTestData_t *rows[sizeof(gso_tables) / sizeof(gso_tables[0])], *old[sizeof(gso_tables) / sizeof(gso_tables[0])];
    FOR_LOOP(i, sizeof(gso_tables) / sizeof(gso_tables[0]))
        old[i] = G_SetSLKRows(gso_tables[i].table, rows[i] = parse_slk_string(gso_tables[i].slk));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][PLAYER_NEUTRAL_PASSIVE] = level.alliances[PLAYER_NEUTRAL_PASSIVE][0] = 1u << ALLIANCE_PASSIVE;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = i ? kPlayerTypeComputer : kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[6].playerType = kPlayerTypeNone;
    level.time = 5000;
    T_ASSERT(run_test_jass(gso_jass));
    T_ASSERT(check_jass(fn));
    reset_entities();
    FOR_LOOP(i, sizeof(gso_tables) / sizeof(gso_tables[0])) {
        G_SetSLKRows(gso_tables[i].table, old[i]);
        free_slk_rows(rows[i]);
    }
}

TEST(wc3_group_smart_orders, a_group_does_not_walk_to_what_it_cannot_use) { gso_check("group_smart"); }
TEST(wc3_group_smart_orders, one_unit_walks_to_it) { gso_check("unit_smart"); }
TEST(wc3_group_smart_orders, the_rest_is_a_point_order) { gso_check("to_the_place"); }
TEST(wc3_group_smart_orders, a_slot_nobody_plays_is_a_player) { gso_check("nobodys_units"); }

#endif
