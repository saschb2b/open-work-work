#ifdef BZ_TESTS
/* What a computer's Hero buys (#1575). Measured in 1.29.2 with tools/parity/probes/ai-item-rules.j
 * (docs/games/warcraft-3/ai-item-rules.md): a shop looks round every two seconds. A Hero that has come into its reach buys
 * the first thing of a fixed list that it lacks and needs, then nothing until it has left and come back. Ours bought the
 * ware with the highest ItemData.prio, a Moonstone too, and one more at every look. */
#include "t_utils.h"
#include "../ai/bot_items.h"
#include "../units/stock.h"

#define AIV(a, b, c, d) MAKEFOURCC(a, b, c, d)

enum {
    AIV_BOT = 2,   // player slot of the computer whose script runs
    AIV_LOOK = 20, // frames between two looks of a shop
    AIV_NEAR = 200, // world units from the shop, in its reach of 450
    AIV_FAR = 900, // world units, out of it
};

/* 1.29.2's list and a Moonstone, which no computer buys. Its prio is the highest here and it is cheap. */
static char const aiv_items[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\nC;X5;K\"stockRegen\"\nC;X6;K\"uses\"\nC;X7;K\"prio\"\n"
    "C;Y2;X1;K\"moon\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K50\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K999\n"
    "C;Y3;X1;K\"plcl\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K70\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K90\n"
    "C;Y4;X1;K\"pman\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K200\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K80\n"
    "C;Y5;X1;K\"phea\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K70\n"
    "C;Y6;X1;K\"ofir\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K325\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K60\n"
    "C;Y7;X1;K\"stwp\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K350\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K50\n"
    "C;Y8;X1;K\"sreg\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K100\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K40\n"
    "C;Y9;X1;K\"hslv\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K100\nC;X4;K9\nC;X5;K60\nC;X6;K3\nC;X7;K30\n"
    "C;Y10;X1;K\"rnec\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K9\nC;X5;K60\nC;X6;K1\nC;X7;K20\nE\n";
static char const aiv_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataC1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nC;X4;K1\nE\n";

typedef struct { slkTestData_t *items, *old_items, *abil, *old_abil; edict_t *shop; } aivFix_t;

/* A shop at the origin, open since long ago, with nine of each thing. */
static edict_t *aiv_shop(uint32_t type, uint32_t owner, UnitProfile_t const *wares) {
    static UnitAbilities_t const abilities = { .abilList = "Apit,Asid" };
    edict_t *shop = alloc_test_unit(type, 0, 0);
    shop->data.UnitProfile = wares, shop->data.UnitAbilities = &abilities;
    shop->s.player = owner;
    shop->svflags |= SVF_MONSTER;
    shop->health.value = shop->health.max_value = 500;
    shop->spawn_time = 0;
    gi.LinkEntity(shop);
    G_SetStockSlots(shop, true, 11);
    G_UpdateShopItemStock(shop);
    FOR_LOOP(i, G_GetStock(shop)->item_count) G_GetStock(shop)->items[i].current = 9;
    return shop;
}

/* A Goblin Merchant and a computer with 5000 gold whose script lets Heroes buy. */
static void aiv_begin(aivFix_t *f) {
    static UnitProfile_t const wares = { .sellItems = "moon,plcl,pman,phea,ofir,stwp,sreg,hslv,rnec" };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[1].playerType = kPlayerTypeHuman;
    info->players[AIV_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    f->items = parse_slk_string(aiv_items), f->old_items = G_SetSLKRows("ItemData", f->items);
    f->abil = parse_slk_string(aiv_abilities), f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    level.time = 10000;
    f->shop = aiv_shop(AIV('n','g','m','e'), PLAYER_NEUTRAL_PASSIVE, &wares);
    game.clients[AIV_BOT].connected = true;
    game.clients[AIV_BOT].ps.number = AIV_BOT;
    game.clients[AIV_BOT].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    T_ASSERT(G_BotStart(&game.clients[AIV_BOT].ps, "test_idle.ai", BOT_MELEE));
    level.bots[AIV_BOT].flags |= BOT_HEROES_BUY_ITEMS;
}

static void aiv_end(aivFix_t *f) {
    G_BotStop(AIV_BOT);
    G_BotShopsReset();
    reset_entities();
    free_slk_rows(G_SetSLKRows("ItemData", f->old_items)), free_slk_rows(G_SetSLKRows("AbilityData", f->old_abil));
}

/* A whole unit of the computer's with an inventory: a Paladin of level 3, or a Footman who carries things. */
static edict_t *aiv_unit(uint32_t type, float x) {
    static UnitAbilities_t const pack = { .abilList = "AInv" };
    static UnitBalance_t const hero = { .strength = 20 }, soldier = { .speed = 270 };
    edict_t *unit = alloc_test_unit(type, x, 0);
    unit->s.player = AIV_BOT;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->data.UnitAbilities = &pack;
    unit->data.UnitBalance = type == AIV('H','p','a','l') ? &hero : &soldier;
    unit->unit_state->hero.level = 3;
    unit->health.value = unit->health.max_value = 1000;
    unit->mana.value = unit->mana.max_value = 300;
    gi.LinkEntity(unit);
    return unit;
}

static void aiv_put(edict_t *unit, float x) {
    unit->s.origin2.x = x;
    gi.LinkEntity(unit);
}

/* The computer's own frames alone: nobody walks, no wound heals. */
static void aiv_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_BotRunFrame();
}

/* How many of the type the unit carries, or how many things at all for 0. */
static uint32_t aiv_has(edict_t *unit, uint32_t type) {
    uint32_t count = 0;
    FOR_LOOP(slot, MAX_INVENTORY) {
        edict_t const *item = G_InventoryItem(unit, slot);
        count += item && (!type || item->class_id == type);
    }
    return count;
}

/* It stood 10 s at the shop with one Scroll of Town Portal; 1.29.2 bought the next thing 2 s after it had come back. */
TEST(wc3_bot_shop, a_hero_buys_one_thing_each_time_it_comes) {
    aivFix_t f;
    aiv_begin(&f);
    edict_t *hero = aiv_unit(AIV('H','p','a','l'), AIV_FAR);
    aiv_run(2 * AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 0);
    aiv_put(hero, AIV_NEAR);
    aiv_run(AIV_LOOK - 1);
    T_EQ(aiv_has(hero, 0), 0);
    aiv_run(1);
    T_EQ(aiv_has(hero, AIV('s','t','w','p')), 1);
    T_EQ(game.clients[AIV_BOT].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 350);
    aiv_run(5 * AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 1); /* ours bought at every look */
    aiv_put(hero, AIV_FAR);
    aiv_run(AIV_LOOK);
    aiv_put(hero, AIV_NEAR);
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(hero, AIV('p','h','e','a')), 1);
    T_EQ(aiv_has(hero, 0), 2);
    aiv_put(hero, AIV_FAR);
    aiv_run(AIV_LOOK);
    aiv_put(hero, AIV_NEAR);
    aiv_run(2 * AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 2); /* whole and full of mana it needs nothing more of the list; the Moonstone is not on it */
    aiv_end(&f);
}

/* Sends a new Paladin with a Scroll of Town Portal to the shop and says what else it carries then, 0 for nothing. */
static uint32_t aiv_buys(void (*prepare)(edict_t *)) {
    uint32_t bought = 0;
    edict_t *hero = aiv_unit(AIV('H','p','a','l'), AIV_FAR);
    T_ASSERT(G_AddItemToSlot(hero, SP_SpawnAtLocation(AIV('s','t','w','p'), AIV_BOT, &hero->s.origin2), 0));
    prepare(hero);
    aiv_run(2 * AIV_LOOK);
    aiv_put(hero, AIV_NEAR);
    aiv_run(AIV_LOOK);
    if (G_InventoryItem(hero, 1)) bought = G_InventoryItem(hero, 1)->class_id;
    G_FreeEdict(hero);
    aiv_run(AIV_LOOK);
    return bought;
}

static void aiv_whole(edict_t *hero) { (void)hero; }

static void aiv_fist(edict_t *hero) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    hero->data.UnitWeapons = &weapons;
    hero->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
}

static void aiv_staff(edict_t *hero) {
    aiv_fist(hero);
    hero->unit_state->attack1.targetsAllowed |= WC3_TARGET_FLAG_AIR;
}

/* A Potion of Healing comes before the mana potions, so these carry one. */
static void aiv_healed(edict_t *hero) { T_ASSERT(G_AddItemToSlot(hero, SP_SpawnAtLocation(AIV('p','h','e','a'), AIV_BOT, &hero->s.origin2), 2)); }
static void aiv_spent_99(edict_t *hero) { aiv_healed(hero), hero->mana.value = 201; }
static void aiv_spent_100(edict_t *hero) { aiv_healed(hero), hero->mana.value = 200; }

static void aiv_dry(edict_t *hero) {
    aiv_spent_100(hero);
    T_ASSERT(G_AddItemToSlot(hero, SP_SpawnAtLocation(AIV('p','m','a','n'), AIV_BOT, &hero->s.origin2), 3));
    hero->mana.value = 100;
}

static void aiv_half_dry(edict_t *hero) { aiv_dry(hero), hero->mana.value = 101; }

static void aiv_young(edict_t *hero) { hero->unit_state->hero.level = 2; }
static void aiv_sore(edict_t *hero) { hero->health.value = 701; }
static void aiv_wounded(edict_t *hero) { hero->health.value = 700; }

/* Two Footmen beside the shop and the Hero itself, 150 hit points short each. */
static void aiv_hurt(edict_t *hero) {
    hero->health.value = 850;
    FOR_LOOP(i, 2) aiv_unit(AIV('h','f','o','o'), AIV_NEAR + 100 * (i + 1))->health.value = 850;
}

/* shop-orb-ground, shop-orb-air, shop-mana, shop-mana-less, shop-clarity and shop-scroll of the probe. The Salve's and the
 * Rod of Necromancy's needs were read in the program. */
TEST(wc3_bot_shop, what_it_needs_says_what_it_buys) {
    aivFix_t f;
    aiv_begin(&f);
    T_EQ(aiv_buys(aiv_whole), AIV('p','h','e','a'));
    T_EQ(aiv_buys(aiv_fist), AIV('o','f','i','r')); /* one that cannot strike at the air */
    T_EQ(aiv_buys(aiv_staff), AIV('p','h','e','a'));
    T_EQ(aiv_buys(aiv_spent_99), 0);
    T_EQ(aiv_buys(aiv_spent_100), AIV('p','m','a','n'));
    T_EQ(aiv_buys(aiv_dry), AIV('p','l','c','l'));
    T_EQ(aiv_buys(aiv_half_dry), 0);
    T_EQ(aiv_buys(aiv_young), AIV('r','n','e','c'));
    T_EQ(aiv_buys(aiv_sore), AIV('p','h','e','a'));
    T_EQ(aiv_buys(aiv_wounded), AIV('h','s','l','v'));
    T_EQ(aiv_buys(aiv_hurt), AIV('s','r','e','g')); /* before all others */
    aiv_end(&f);
}

/* shop-two-heroes: the shop has one customer of the player. The first left its reach at 9.6 s. The look at 10 s found him
 * gone and the one at 12 s served the second. */
TEST(wc3_bot_shop, the_next_hero_buys_once_the_first_has_left) {
    aivFix_t f;
    aiv_begin(&f);
    edict_t *first = aiv_unit(AIV('H','p','a','l'), AIV_FAR), *second = aiv_unit(AIV('H','p','a','l'), AIV_FAR);
    edict_t *footman = aiv_unit(AIV('h','f','o','o'), AIV_NEAR);
    aiv_run(2 * AIV_LOOK);
    aiv_put(first, AIV_NEAR);
    aiv_put(second, AIV_NEAR + 50);
    aiv_run(3 * AIV_LOOK);
    T_EQ(aiv_has(first, 0), 1);
    T_EQ(aiv_has(second, 0), 0);
    aiv_put(first, AIV_FAR);
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(second, 0), 0);
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(second, AIV('s','t','w','p')), 1);
    T_EQ(aiv_has(first, 0), 1);
    T_EQ(aiv_has(footman, 0), 0); /* only Heroes buy, and one who stands there keeps none from it (shop-footman-first) */
    aiv_end(&f);
}

/* SetHeroesBuyItems off, a full pack, no gold, and a game that was loaded or paused with the Hero at the counter. */
TEST(wc3_bot_shop, what_keeps_it_from_buying) {
    aivFix_t f;
    aiv_begin(&f);
    edict_t *hero = aiv_unit(AIV('H','p','a','l'), AIV_NEAR);
    aiv_run(3 * AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 0); /* it stood there before its computer looked round for the first time */
    aiv_put(hero, AIV_FAR);
    level.bots[AIV_BOT].flags &= ~BOT_HEROES_BUY_ITEMS;
    aiv_run(AIV_LOOK);
    aiv_put(hero, AIV_NEAR);
    aiv_run(AIV_LOOK);
    level.bots[AIV_BOT].flags |= BOT_HEROES_BUY_ITEMS;
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 0);
    aiv_put(hero, AIV_FAR);
    game.clients[AIV_BOT].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 49;
    aiv_run(AIV_LOOK);
    aiv_put(hero, AIV_NEAR);
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 0);
    game.clients[AIV_BOT].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    aiv_put(hero, AIV_FAR);
    FOR_LOOP(slot, G_InventoryCapacity(hero))
        T_ASSERT(G_AddItemToSlot(hero, SP_SpawnAtLocation(AIV('m','o','o','n'), AIV_BOT, &hero->s.origin2), slot));
    aiv_run(AIV_LOOK);
    aiv_put(hero, AIV_NEAR);
    aiv_run(2 * AIV_LOOK);
    T_EQ(aiv_has(hero, AIV('m','o','o','n')), G_InventoryCapacity(hero));
    T_EQ(game.clients[AIV_BOT].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5000);
    aiv_end(&f);
}

/* Its own shop sells what it makes and what a script has added. A Potion of Healing waits for the hall that ItemFunc.txt
 * asks for there; a Goblin Merchant's does not. */
TEST(wc3_bot_shop, its_own_shop_sells_what_is_unlocked_and_added) {
    static UnitProfile_t const wares = { .makeItems = "moon,phea" };
    aivFix_t f;
    aiv_begin(&f);
    G_FreeEdict(f.shop);
    f.shop = aiv_shop(AIV('h','v','l','t'), AIV_BOT, &wares);
    T_ASSERT(G_AddItemStock(f.shop, AIV('p','l','c','l'), 1, 1));
    edict_t *hero = aiv_unit(AIV('H','p','a','l'), AIV_FAR);
    hero->mana.value = 50;
    aiv_run(2 * AIV_LOOK);
    aiv_put(hero, AIV_NEAR);
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 1);
    T_EQ(aiv_has(hero, AIV('p','l','c','l')), 1);
    FOR_LOOP(i, G_GetStock(f.shop)->item_count)
        T_EQ(G_GetStock(f.shop)->items[i].current, G_GetStock(f.shop)->items[i].id == AIV('p','l','c','l') ? 0 : 9);
    aiv_end(&f);
}

/* shop-inside: a Hero beside a new Arcane Vault bought at 2.003 s. Ours sold in the Vault's first frame. A new Goblin
 * Merchant opens with its first look. */
TEST(wc3_bot_shop, a_new_shop_sells_after_two_seconds) {
    static UnitProfile_t const wares = { .makeItems = "stwp", .sellItems = "stwp" };
    aivFix_t f;
    aiv_begin(&f);
    aiv_run(2 * AIV_LOOK);
    FOR_LOOP(own, 2) {
        G_FreeEdict(f.shop);
        f.shop = own ? aiv_shop(AIV('h','v','l','t'), AIV_BOT, &wares) : aiv_shop(AIV('n','g','m','e'), PLAYER_NEUTRAL_PASSIVE, &wares);
        f.shop->spawn_time = level.time + FRAMETIME; /* a script's timer makes it before the computer's turn of that frame */
        edict_t *hero = aiv_unit(AIV('H','p','a','l'), AIV_NEAR);
        aiv_run(AIV_LOOK);
        T_EQ(aiv_has(hero, 0), 0);
        aiv_run(1);
        T_EQ(aiv_has(hero, AIV('s','t','w','p')), 1);
        G_FreeEdict(hero);
    }
    aiv_end(&f);
}

/* RemoveUnit leaves a shop standing until the frame's end. One that was due in that frame sold to the next room's Hero. */
TEST(wc3_bot_shop, a_shop_that_goes_sells_nothing) {
    aivFix_t f;
    aiv_begin(&f);
    aiv_run(2 * AIV_LOOK);
    edict_t *hero = aiv_unit(AIV('H','p','a','l'), AIV_NEAR);
    aiv_run(AIV_LOOK - 1);
    G_DeferScriptUnitRemoval(f.shop);
    aiv_run(1);
    T_EQ(aiv_has(hero, 0), 0);
    G_RunDeferredFrees();
    T_ASSERT(!f.shop->inuse);
    aiv_end(&f);
}

/* The Vault's reach goes from its middle to the Hero's edge. The size of the building counted too: 1.29.2 serves nobody
 * from 660, ours still from 750 (shop-reach.j). */
TEST(wc3_bot_shop, the_reach_begins_in_the_middle_of_the_shop) {
    aivFix_t f;
    aiv_begin(&f);
    f.shop->collision = 144;
    edict_t *hero = aiv_unit(AIV('H','p','a','l'), AIV_FAR);
    hero->collision = 32;
    aiv_run(2 * AIV_LOOK);
    aiv_put(hero, 490);
    aiv_run(2 * AIV_LOOK);
    T_EQ(aiv_has(hero, 0), 0);
    aiv_put(hero, 480);
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(hero, AIV('s','t','w','p')), 1);
    aiv_end(&f);
}

/* Every trigger of a frame's sales read the last one, so all Heroes of the probe seemed to have bought the same. */
TEST(wc3_bot_shop, each_sale_of_a_frame_names_its_own_item) {
    static UnitProfile_t const wares = { .sellItems = "phea" };
    aivFix_t f;
    aiv_begin(&f);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer sales = 0\n"
        "endglobals\n"
        "function OnSale takes nothing returns nothing\n"
        "  set sales = sales + 1\n"
        "  call BJassAssert(UnitHasItem(GetBuyingUnit(), GetSoldItem()), \"the buyer has the item sold\")\n"
        "  call BJassAssert(GetSoldUnit() == null, \"no unit is sold\")\n"
        "endfunction\n"
        "function Done takes nothing returns nothing\n"
        "  call BJassAssert(sales == 2, \"two sales\")\n"
        "  call BJassAssert(GetSoldItem() == null, \"no item outside a sale\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_SELL_ITEM, null)\n"
        "  call TriggerAddAction(t, function OnSale)\n"
        "endfunction\n"));
    aiv_put(aiv_shop(AIV('n','g','m','e'), PLAYER_NEUTRAL_PASSIVE, &wares), 4 * AIV_FAR);
    edict_t *first = aiv_unit(AIV('H','p','a','l'), AIV_FAR), *second = aiv_unit(AIV('H','p','a','l'), 5 * AIV_FAR);
    aiv_run(2 * AIV_LOOK);
    aiv_put(first, AIV_NEAR);
    aiv_put(second, 4 * AIV_FAR + AIV_NEAR);
    aiv_run(AIV_LOOK);
    T_EQ(aiv_has(first, AIV('s','t','w','p')), 1);
    T_EQ(aiv_has(second, AIV('p','h','e','a')), 1);
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Done", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    aiv_end(&f);
}

#endif
