#ifdef BZ_TESTS
#include "t_utils.h"
#include "jass/jass.h"

/* channel-end-order.j (#1803). Both scopes see the old order and the cleared
 * marker. A new order from inside the first scope takes effect before the second. */
static char const cio_rows[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\n"
    "C;X5;K\"Area1\"\nC;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\n"
    "C;X9;K\"DataB1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"levels\"\n"
    "C;Y2;X1;K\"AUdd\"\nC;X2;K\"AUdd\"\nC;X3;K\"air,ground,structure,ward\"\nC;X4;K1000\n"
    "C;X5;K300\nC;X6;K35\nC;X7;K35\nC;X8;K0.04\nC;X9;K1\nC;X10;K\"BUdd\"\nC;X11;K1\nE\n";

static char const cio_script[] =
    "globals\n"
    " unit u = null\n integer stage = 0\n integer seen = -1\n integer direct = -1\n"
    " integer marker = -1\n integer later = -1\n integer sequence = 0\n integer finishes = 0\n"
    "endglobals\n"
    "function EndPlayer takes nothing returns nothing\n"
    " set seen = GetUnitCurrentOrder(u)\n"
    " set marker = GetUnitAbilityLevel(u,'BUdd')\n"
    " set sequence = 10*sequence + 1\n"
    " if stage == 3 then\n"
    "  call IssuePointOrder(u,\"move\",812,512)\n"
    " elseif stage == 4 or stage == 7 then\n"
    "  call RemoveUnit(u)\n"
    " elseif stage == 5 then\n"
    "  call KillUnit(u)\n"
    " endif\n"
    "endfunction\n"
    "function EndUnit takes nothing returns nothing\n"
    " set direct = GetUnitCurrentOrder(GetTriggerUnit())\n"
    " set sequence = 10*sequence + 2\n"
    "endfunction\n"
    "function NextEvent takes nothing returns nothing\n"
    " if stage != 0 then\n"
    "  set later = GetUnitCurrentOrder(GetTriggerUnit())\n"
    "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_DEATH then\n"
    "   set sequence = 10*sequence + 3\n"
    "  elseif GetIssuedOrderId() == OrderId(\"move\") then\n"
    "   set sequence = 10*sequence + 4\n"
    "  else\n"
    "   set sequence = 10*sequence + 5\n"
    "  endif\n"
    " endif\n"
    "endfunction\n"
    "function Finished takes nothing returns nothing\n set finishes = finishes+1\nendfunction\n"
    "function StopCast takes nothing returns nothing\n set stage = 1\n call IssueImmediateOrder(u,\"stop\")\nendfunction\n"
    "function Die takes nothing returns nothing\n set stage = 2\n call KillUnit(u)\nendfunction\n"
    "function MoveInEnd takes nothing returns nothing\n set stage = 3\n call IssueImmediateOrder(u,\"stop\")\nendfunction\n"
    "function RemoveInEnd takes nothing returns nothing\n set stage = 4\n call IssueImmediateOrder(u,\"stop\")\nendfunction\n"
    "function KillAgain takes nothing returns nothing\n set stage = 5\n call KillUnit(u)\nendfunction\n"
    "function MoveCast takes nothing returns nothing\n set stage = 6\n call IssuePointOrder(u,\"move\",812,512)\nendfunction\n"
    "function RemoveOnDeath takes nothing returns nothing\n set stage = 7\n call KillUnit(u)\nendfunction\n"
    "function Check takes nothing returns nothing\n"
    " call BJassAssert(seen == OrderId(\"deathanddecay\"),\"player ENDCAST order \"+I2S(seen))\n"
    " call BJassAssert(marker == 0 and finishes == 0,\"cleanup before ENDCAST alone\")\n"
    " if stage == 7 then\n"
    "  call BJassAssert(sequence == 13 and later == 0,\"pending removal lost death event \"+I2S(sequence))\n"
    "  return\n"
    " endif\n"
    " if stage == 4 then\n"
    "  call BJassAssert(sequence == 1,\"removed unit cannot take Stop\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 0,\"removed unit retained its channel order\")\n"
    "  return\n"
    " endif\n"
    " if stage == 3 then\n"
    "  call BJassAssert(direct == OrderId(\"move\") and sequence == 1425,\"nested Move \"+I2S(sequence))\n"
    " else\n"
    "  call BJassAssert(direct == seen,\"unit ENDCAST order \"+I2S(direct))\n"
    " endif\n"
    " if stage == 2 or stage == 5 then\n"
    "  call BJassAssert(later == 0 and sequence == 123,\"death \"+I2S(sequence))\n"
    " elseif stage == 6 then\n"
    "  call BJassAssert(later == OrderId(\"move\") and sequence == 124,\"move \"+I2S(sequence))\n"
    " else\n"
    "  call BJassAssert(later == OrderId(\"stop\") and GetUnitCurrentOrder(u) == 0,\"stop\")\n"
    "  call BJassAssert(stage != 1 or sequence == 125,\"stop sequence \"+I2S(sequence))\n"
    " endif\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local group g = CreateGroup()\n local trigger t = CreateTrigger()\n"
    " call GroupEnumUnitsOfPlayer(g,Player(0),null)\n set u = FirstOfGroup(g)\n call DestroyGroup(g)\n"
    " call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_ENDCAST,null)\n"
    " call TriggerAddAction(t,function EndPlayer)\n set t = CreateTrigger()\n"
    " call TriggerRegisterUnitEvent(t,u,EVENT_UNIT_SPELL_ENDCAST)\n"
    " call TriggerAddAction(t,function EndUnit)\n set t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_FINISH,null)\n"
    " call TriggerAddAction(t,function Finished)\n set t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_ORDER,null)\n"
    " call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER,null)\n"
    " call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_DEATH,null)\n"
    " call TriggerAddAction(t,function NextEvent)\n"
    "endfunction\n";

static void cio_cut(cstring_t action) {
    static UnitAbilities_t const abilities = { .abilList = "AUdd" };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(cio_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), 512, 512);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->die = unit_die;
    unit->stand = unit_stand;
    unit->health.value = unit->health.max_value = 2000;
    unit->mana.value = unit->mana.max_value = 500;
    unit->data.UnitAbilities = &abilities;
    unit_stand(unit);
    T_ASSERT(run_test_jass_reforged(cio_script));
    vec2_t point = { 612, 512 };
    T_ASSERT(unit_issueorder(unit, "deathanddecay", &point));
    FOR_LOOP(i, 10) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
    G_RunEventsNow();
    T_ASSERT(S_SpellIsChanneling(unit));
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("deathanddecay"));
    T_EQ(G_UnitStatusLevel(unit, FS_SLKKey("BUdd")), 1u);
    jass_callbyname(level.vm, action, false);
    G_RunEventsNow();
    jass_callbyname(level.vm, "Check", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", action, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(!S_SpellIsChanneling(unit));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
    setup_test_world();
}

TEST(wc3_channel_interrupt_order, stop) { cio_cut("StopCast"); }
TEST(wc3_channel_interrupt_order, death) { cio_cut("Die"); }
TEST(wc3_channel_interrupt_order, nested_move) { cio_cut("MoveInEnd"); }
TEST(wc3_channel_interrupt_order, removed_by_callback) { cio_cut("RemoveInEnd"); }
TEST(wc3_channel_interrupt_order, repeated_death) { cio_cut("KillAgain"); }
TEST(wc3_channel_interrupt_order, move) { cio_cut("MoveCast"); }
TEST(wc3_channel_interrupt_order, pending_removal_still_owes_death) { cio_cut("RemoveOnDeath"); }
#endif
