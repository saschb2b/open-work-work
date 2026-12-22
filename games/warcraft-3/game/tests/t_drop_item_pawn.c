#ifdef BZ_TESTS

/* #1715: UnitDropItemTarget onto a shop sells the item. 1.29.2 (tools/parity/probes/drop-item-pawn.j, a Goblin
 * Merchant of collision 50 and Paladins of 32) answered true, walked each Hero in and sold at 226 to 231 from the
 * merchant's centre, from 306, 400 and 900 away alike: GiveItemRange 150 plus both radii, not PawnItemRange. It paid
 * PawnItemRate of the cost rounded down, scaled by the charges left (Circlet of Nobility 175: 87; a Healing Salve of
 * 100 with 1 of 3 charges: 16). The engine answered false and kept the item. */

#include "t_drop_item_pawn.h"
#include "t_gain_text.h"

/* Runs the scheduler until the Hero no longer carries the item; returns the frames used. */
static uint32_t dip_run(dipFix_t *f) {
    uint32_t frame;
    for (frame = 0; frame < DIP_FRAMES && G_InventoryItem(f->hero, 0) == f->item; frame++) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    return frame;
}

/* The script's call, as the probe makes it: the Hero of player 0 drops its first item onto the 'hpea'. */
static char const dip_script[] =
    "function main takes nothing returns nothing\n"
    "    local group g = CreateGroup()\n"
    "    local unit u\n"
    "    local unit h = null\n"
    "    local unit s = null\n"
    "    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2000.0, null)\n"
    "    loop\n"
    "        set u = FirstOfGroup(g)\n"
    "        exitwhen u == null\n"
    "        call GroupRemoveUnit(g, u)\n"
    "        if GetUnitTypeId(u) == 'hfoo' then\n"
    "            set h = u\n"
    "        elseif GetUnitTypeId(u) == 'hpea' then\n"
    "            set s = u\n"
    "        endif\n"
    "    endloop\n"
    "    call BJassAssert(h != null and s != null, \"the Hero and the shop are in play\")\n"
    "    call BJassAssert(UnitDropItemTarget(h, UnitItemInSlot(h, 0), s), \"UnitDropItemTarget onto a shop answers true\")\n"
    "endfunction\n";

/* From 306, inside PawnItemRange but outside the handoff reach, the Hero walks in and sells on entering it. */
TEST(wc3_drop_item_pawn, script_drop_onto_a_shop_walks_in_and_sells) {
    dipFix_t f;
    float gap;
    dip_setup(&f, 306.0f, 175, 0, 0);
    T_ASSERT(run_test_jass(dip_script));
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item); /* not sold from where it stood */
    T_EQ(dip_gold(&f), 0);
    T_ASSERT(dip_run(&f) < DIP_FRAMES);
    gap = Vector2_distance(&f.hero->s.origin2, &f.shop->s.origin2);
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(dip_gold(&f), 87); /* 175 * 0.5 rounded down */
    T_ASSERT(gap <= DIP_GIVE_REACH);
    T_ASSERT(gap > DIP_GIVE_REACH - 30.0f); /* sold on entering the reach, not walked on to the shop */
}

/* A charged item pays for the charges it has left, rounded down: 100 * 0.5 * 1 / 3 is 16. */
TEST(wc3_drop_item_pawn, a_part_used_item_pays_its_charges_rounded_down) {
    dipFix_t f;
    dip_setup(&f, DIP_GIVE_REACH - 10.0f, 100, 3, 1);
    f.hero->facing = M_PI; /* Face the shop for the immediate charged-sale control. */
    T_ASSERT(run_test_jass(dip_script));
    T_NULL(G_InventoryItem(f.hero, 0)); /* within the reach: sold at once */
    T_EQ(dip_gold(&f), 16);
}

/* #2139: upkeep taxes the price. Boots of Speed (250) sold for 125 gold gave 87 at Low Upkeep in 1.29.2
 * (tools/parity/probes/upkeep-gains.j), here all of it. The text is the whole price, styled as a bounty's
 * (input-gain-text.j), so lumber has none (#2903). Here a sale had no text. */
TEST(wc3_drop_item_pawn, a_sold_item_pays_upkeep) {
    dipFix_t f;
    dip_setup(&f, DIP_GIVE_REACH - 10.0f, 250, 0, 0);
    f.data.lumbercost = 40;
    f.hero->facing = M_PI; /* Face the shop for the immediate sale. */
    f.clent->client->ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE] = 70;
    f.clent->client->ps.stats[PLAYERSTATE_LUMBER_UPKEEP_RATE] = 100;
    f.clent->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    gtx_begin();
    T_ASSERT(run_test_jass(dip_script));
    T_STREQ(gtx_end(), "+125");
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(dip_gold(&f), 87);
    T_EQ(f.clent->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 20);
}

#endif
