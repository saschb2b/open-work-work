#ifdef BZ_TESTS
/*
 * t_potion_while_aiming.c - a potion drunk while a spell waits for its target leaves the spell its target (#3302).
 *
 * Storm Bolt's button, the potion's key, then a click on an enemy: the potion had written its own ability into the open
 * target mode, so the click gave an order of the potion's and no bolt flew.
 */
#include "t_quick_cast.h"

static char const pwa_rows[] =
    "ID;PWXL;N;E\nB;X7;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\nC;X7;K\"DataC1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X6;K6\nC;X7;K1\n" /* six slots whose items may be used */
    "C;X1;Y3;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral,organic\"\nC;X5;K600\nC;X6;K100\n"
    "C;X1;Y4;K\"AIh1\"\nC;X2;K\"AIhe\"\nC;X3;K1\nC;X4;K\"_\"\nC;X6;K180\n"
    "E\n";

TEST(wc3_potion_while_aiming, the_click_still_throws_the_bolt) {
    static UnitAbilities_t const kit = { .abilList = "AInv,AHtb" };
    static ItemData_t const healing = { .abilList = "AIh1", .cooldownID = "AIhe", .uses = 1, .usable = true, .perishable = true };
    qcWorld_t w = qc_begin("-", false);
    slkTestData_t *rows = parse_slk_string(pwa_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 200), *potion = alloc_test_unit(QC('p', 'h', 'e', 'a'), 16, 0);
    char number[16];
    w.caster->data.UnitAbilities = &kit, w.caster->health.value = 100;
    potion->targtype = TARG_ITEM, potion->data.ItemData = &healing;
    G_AddItem(potion)->in_world = true, G_GetItem(potion)->inventory_slot = -1;
    T_ASSERT(G_AddItemToSlot(w.caster, potion, 0));
    G_GetItem(potion)->charges = 1;

    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "AHtb" });
    T_ASSERT(qc_targeting(&w));
    G_ClientCommand(w.player, 2, (cstring_t[]){ "inventory", "0" });
    T_FEQ(w.caster->health.value, 280.0f, 0.01f);
    T_ASSERT(qc_targeting(&w));
    snprintf(number, sizeof(number), "%d", foe->s.number);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "select", number });
    T_EQ(G_GetIssuedOrderId(w.caster), G_OrderId("thunderbolt"));
    T_EQ(G_GetIssuedOrderTarget(w.caster), foe);
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
    qc_end(&w);
}
#endif
