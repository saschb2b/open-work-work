/* t_figurine_events.c - #3078: an item that makes several units tells of each before it makes the next. For the eight
 * skeletons of the Book of the Dead 1.29.2 ran "filter, summon trigger" eight times over inside UnitUseItem
 * (tools/parity/probes/enter-ways.j, case "figurine"), and twice for the Spirit Wolves of a Far Seer (joins2.j). Ours made
 * all of them and then ran the triggers, so one that counts the units on the map, or removes the unit it gets, saw another
 * map for every unit but the last. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define FEV_BOOK MAKEFOURCC('A','I','f','s')
#define FEV_WOLVES MAKEFOURCC('A','O','s','f')

/* The Book's row with one Footman (DataC) and two Peasants (DataD) in place of its skeletons, and Feral Spirit's with
 * two Footmen (UnitID, DataB) in place of its wolves. */
static char const fev_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AIfs\"\nC;X2;K\"AIfs\"\nC;X3;K1\nC;X4;K60\nC;X5;K100\nC;X6;K1\nC;X7;K2\nC;X8;K\"hfoo\"\nC;X9;K\"hpea\"\n"
    "C;X1;Y3;K\"AOsf\"\nC;X2;K\"AOsf\"\nC;X3;K1\nC;X4;K60\nC;X5;K100\nC;X6;K0\nC;X7;K2\nC;X10;K\"hfoo\"\nE\n";

/* The trigger writes down how many units its player has at that moment, the item's bearer among them. */
static char const fev_script[] =
    "globals\n"
    "  string fev_log = \"\"\n"
    "endglobals\n"
    "function fev_summoned takes nothing returns nothing\n"
    "  local group g = CreateGroup()\n"
    "  local integer n = 0\n"
    "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
    "  loop\n"
    "    exitwhen FirstOfGroup(g) == null\n"
    "    call GroupRemoveUnit(g, FirstOfGroup(g))\n"
    "    set n = n + 1\n"
    "  endloop\n"
    "  set fev_log = fev_log + I2S(n) + \" \"\n"
    "endfunction\n"
    "function fev_check_three takes nothing returns nothing\n"
    "  call BJassAssert(fev_log == \"2 3 4 \", \"units at each summon: \" + fev_log)\n"
    "endfunction\n"
    "function fev_check_two takes nothing returns nothing\n"
    "  call BJassAssert(fev_log == \"2 3 \", \"units at each summon: \" + fev_log)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SUMMON, null)\n"
    "  call TriggerAddAction(t, function fev_summoned)\n"
    "endfunction\n";

/* Sends `msg` of `code` to a Paladin and asks the triggers before the frame's own pass, as the script's next line does. */
static void fev_summon(uint32_t code, abilityMsg_t msg, cstring_t check) {
    slkTestData_t *rows = parse_slk_string(fev_abilities), *old = G_SetSLKRows("AbilityData", rows);
    abilityitem_t const item = S_AbilityItem(code);
    spellTarget_t const target = { .type = SPELL_TARGET_NONE };
    edict_t *bearer;
    reset_entities(); setup_test_world(); level.time = 1000;
    T_ASSERT(run_test_jass(fev_script));
    bearer = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0.0f);
    bearer->s.player = 0; bearer->svflags |= SVF_MONSTER;
    T_NOT_NULL(item.ability);
    T_ASSERT(S_AbilityMessage(bearer, msg, &MAKE(abilityCall_t, .item = &item, .target = &target)));
    jass_callbyname(level.vm, check, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", check, jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    reset_entities();
}

TEST(wc3_figurine_events, each_unit_is_told_of_before_the_next_is_made) {
    fev_summon(FEV_BOOK, A_ITEM_USE, "fev_check_three");
}

TEST(wc3_figurine_events, so_is_each_spirit_wolf) { fev_summon(FEV_WOLVES, A_EXECUTE, "fev_check_two"); }
#endif
