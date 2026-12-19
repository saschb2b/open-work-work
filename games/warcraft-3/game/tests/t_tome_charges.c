/*
 * t_tome_charges.c -- a power-up used up on pickup keeps its charge (#1759). 1.29.2 measured with
 * tools/parity/probes/item-effects.j: GetItemCharges of a Tome of Strength (and the other tomes, all authored with
 * one use) reads 1 after a Hero picks it up, while UnitHasItem is false. Ours set the charges to 0 at the pickup, so a
 * pickup or use trigger read 0. tstr and AIsm are the stock 1.29.2 rows; only the model is a fixture placeholder.
 * 1.29.2 reports such a pickup as a pickup and a drop with the tome's death between them, and no use
 * (tools/parity/probes/item-death.j, #2988).
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

char const tc_items[] =
    "ID;PWXL;N;EBB;Y2;X7\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"usable\"\n"
    "C;Y1;X5;K\"powerup\"\nC;Y1;X6;K\"perishable\"\nC;Y1;X7;K\"uses\"\n"
    "C;Y2;X1;K\"tstr\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X3;K\"AIsm\"\nC;Y2;X4;K1\n"
    "C;Y2;X5;K1\nC;Y2;X6;K1\nC;Y2;X7;K1\nE\n";
char const tc_abilities[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K6\nC;Y2;X4;K0\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"AIsm\"\nC;Y3;X2;K\"AIsm\"\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K1\nE\n";

TEST(wc3_tome_charges, a_used_up_tome_keeps_its_charge) {
    static UnitAbilities_t inventory = { .abilList = "AInv", .heroAbilList = "" };
    slkTestData_t *items = parse_slk_string(tc_items), *old_items = G_SetSLKRows("ItemData", items);
    slkTestData_t *abils = parse_slk_string(tc_abilities), *old_abils = G_SetSLKRows("AbilityData", abils);
    edict_t *hero = NULL;

    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit tc_hero = null\n"
        "  item tc_tome = null\n"
        "  integer tc_seen = 0\n"
        "endglobals\n"
        "function TC_Event takes nothing returns nothing\n"
        "  set tc_seen = tc_seen + 1\n"
        "  call BJassAssert(GetItemCharges(GetManipulatedItem()) == 1, \"the used-up tome keeps its charge\")\n"
        "endfunction\n"
        "function TC_Use takes nothing returns nothing\n"
        "  call BJassAssert(false, \"a tome taken reports no use\")\n"
        "endfunction\n"
        "function TC_Pick takes nothing returns nothing\n"
        "  call BJassAssert(UnitAddItem(tc_hero, tc_tome), \"the Hero takes the tome\")\n"
        "  call BJassAssert(not UnitHasItem(tc_hero, tc_tome), \"it is used up\")\n"
        "endfunction\n"
        "function TC_Verify takes nothing returns nothing\n"
        "  call BJassAssert(tc_seen == 2, \"pickup and drop triggers ran \" + I2S(tc_seen) + \" times, not 2\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local trigger u = CreateTrigger()\n"
        "  set tc_hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  set tc_tome = CreateItem('tstr', 64.0, 0.0)\n"
        "  call BJassAssert(GetItemCharges(tc_tome) == 1, \"a tome has one charge\")\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(u, Player(0), EVENT_PLAYER_UNIT_USE_ITEM, null)\n"
        "  call TriggerAddAction(u, function TC_Use)\n"
        "  call TriggerAddAction(t, function TC_Event)\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('H', 'p', 'a', 'l'))
            hero = &globals.edicts[i];
    T_NOT_NULL(hero);
    if (hero) {
        hero->data.UnitAbilities = &inventory;
        jass_callbyname(level.vm, "TC_Pick", true);
        jass_runevents(level.vm);
        G_RunEvents();
        jass_runevents(level.vm);
        jass_callbyname(level.vm, "TC_Verify", true);
        jass_runevents(level.vm);
    }
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
    G_SetSLKRows("ItemData", old_items);
    G_SetSLKRows("AbilityData", old_abils);
    free_slk_rows(items);
    free_slk_rows(abils);
}

#endif
