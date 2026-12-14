#ifdef BZ_TESTS

/* #1715: UnitDropItemTarget onto a shop sells the item. 1.29.2 (tools/parity/probes/drop-item-pawn.j, a Goblin
 * Merchant of collision 50 and Paladins of 32) answered true, walked each Hero in and sold at 226 to 231 from the
 * merchant's centre, from 306, 400 and 900 away alike: GiveItemRange 150 plus both radii, not PawnItemRange. It paid
 * PawnItemRate of the cost rounded down, scaled by the charges left (Circlet of Nobility 175: 87; a Healing Salve of
 * 100 with 1 of 3 charges: 16). The engine answered false and kept the item. */

#include "t_utils.h"

#define DIP_HERO_COLL 32.0f // world units; the Paladin's collision in the probe
#define DIP_SHOP_COLL 50.0f // world units; the Goblin Merchant's collision in the probe
#define DIP_SHOP_CORE 192.0f // world units; half a 12x12-cell pathing core, the edict collision a spawned building gets
#define DIP_GIVE_REACH (150.0f + DIP_HERO_COLL + DIP_SHOP_COLL) // world units; GiveItemRange plus both radii: 232
#define DIP_FRAMES 100 // frames; 10 s, several times the 0.3 s walk from 306

typedef struct {
    edict_t *clent, *hero, *shop, *item;
    ItemData_t data;
    UnitBalance_t bal;
} dipFix_t;

/* A pawn shop ('hpea' with Apit and wares) at the origin and a Hero ('hfoo' with an inventory) east of it carrying a
 * Potion of Restoration whose cost and uses the test sets. */
static void dip_setup(dipFix_t *f, float hero_x, int32_t gold, int32_t uses, int32_t charges) {
    static UnitProfile_t wares = { .sellItems = "spro" };
    static UnitAbilities_t pawnshop = { .abilList = "Apit", .heroAbilList = "" }, pack = { .abilList = "AInv", .heroAbilList = "" };
    reset_entities(); setup_test_world();
    f->clent = &g_edicts[0];
    f->clent->client->ps.number = 0;
    f->clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    f->shop = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    f->shop->data.UnitProfile = &wares; f->shop->data.UnitAbilities = &pawnshop;
    f->shop->s.player = PLAYER_NEUTRAL_PASSIVE; f->shop->collision = DIP_SHOP_CORE; f->shop->spawn_time = G_Time();
    f->shop->svflags |= SVF_MONSTER; /* a unit to the script's group enumeration */
    f->bal = *f->shop->data.UnitBalance; f->bal.collision = DIP_SHOP_COLL; f->shop->data.UnitBalance = &f->bal; /* ucol */
    gi.LinkEntity(f->shop);
    f->hero = alloc_test_unit(MAKEFOURCC('h','f','o','o'), hero_x, 0);
    f->hero->data.UnitAbilities = &pack;
    f->hero->s.model = 1; f->hero->s.player = 0; f->hero->movetype = MOVETYPE_STEP; f->hero->collision = DIP_HERO_COLL;
    f->hero->health.value = f->hero->health.max_value = 100.0f;
    f->hero->unitinfo.MoveSpeed = 270.0f; f->hero->unitinfo.TurnSpeed = 1.0f;
    f->hero->svflags |= SVF_MONSTER; f->hero->stand = unit_stand; f->hero->think = monster_think;
    unit_stand(f->hero);
    gi.LinkEntity(f->hero);
    f->item = alloc_test_unit(MAKEFOURCC('s','p','r','o'), hero_x, 0);
    SP_SpawnItem(f->item);
    f->data = *G_ItemData(MAKEFOURCC('s','p','r','o'));
    f->data.goldcost = gold; f->data.lumbercost = 0; f->data.uses = uses; f->data.pawnable = true;
    f->item->data.ItemData = &f->data;
    G_GetItem(f->item)->charges = charges;
    G_AddItemToSlot(f->hero, f->item, 0);
}

static int32_t dip_gold(dipFix_t const *f) { return f->clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }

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
    T_ASSERT(run_test_jass(dip_script));
    T_NULL(G_InventoryItem(f.hero, 0)); /* within the reach: sold at once */
    T_EQ(dip_gold(&f), 16);
}

#endif
