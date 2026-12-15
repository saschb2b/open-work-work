#ifndef T_DROP_ITEM_PAWN_H
#define T_DROP_ITEM_PAWN_H
#ifdef BZ_TESTS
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
#endif
#endif
