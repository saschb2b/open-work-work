#ifdef BZ_TESTS

/* Hiring a unit from a guarded neutral building provokes its guards. Units\MiscGame.txt gives the radius per kind of
 * sale: UnitSaleAggroRange=600, ItemSaleAggroRange=0 and AbilSaleAggroRange=0 in 1.29.2, so only a unit sale does.
 * Nothing read the keys, and mercenaries were hired beside a sleeping camp with no reaction. */

#include "../g_local.h"
#include "t_utils.h"
#include "../units/stock.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

/* A shop at the origin, its customer 100 east, one guard anchored 400 from the shop and one 700 from it. */
typedef struct {
    edict_t *player, *shop, *buyer, *near, *far;
    stbIniCache_t misc;
    float hour;
} saleCamp_t;

static edict_t *sale_unit(uint32_t class_id, float x, float y, uint32_t owner) {
    edict_t *ent = alloc_test_unit(class_id, x, y);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 100.0f;
    ent->targtype = TARG_GROUND;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->stand = unit_stand;
    ent->die = unit_die;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static edict_t *sale_creep(float x, float y) {
    edict_t *ent = sale_unit(MAKEFOURCC('h','f','o','o'), x, y, PLAYER_NEUTRAL_AGGRESSIVE);
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = 30;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    ent->runtime.acquisition_range = 200; /* what a melee map's script gives a camp; the customer stays outside it */
    ((sleep_t *)G_AddSleep(ent))->can_sleep = true;
    G_CreepGuardInit(ent);
    ai_stand(ent);
    return ent;
}

/* `items` picks what the shop sells: Healing Salve to a Hero with an inventory, or a mercenary to any unit. */
static void sale_camp(saleCamp_t *f, bool items) {
    static UnitProfile_t profile;
    static UnitAbilities_t wares = { .abilList = "Aneu,Asud", .heroAbilList = "" }, pack = { .abilList = "AInv", .heroAbilList = "" };
    reset_entities(); setup_test_world(); level.time = 1000;
    f->misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    f->hour = G_GetTimeOfDay();
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* an empty slot is nobody's enemy */
    f->player = &g_edicts[0];
    f->player->client->ps.number = 0;
    f->player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2000;
    f->player->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 2000;
    f->player->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 20;
    f->player->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f->buyer = sale_unit(items ? MAKEFOURCC('H','p','a','l') : MAKEFOURCC('h','p','e','a'), 100, 0, 0);
    if (items) f->buyer->data.UnitAbilities = &pack;
    memset(&profile, 0, sizeof(profile));
    *(items ? &profile.sellItems : &profile.sellUnits) = items ? "spro" : "nmer";
    f->shop = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    f->shop->data.UnitProfile = &profile;
    f->shop->data.UnitAbilities = &wares;
    f->shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    f->shop->collision = 32.0f;
    f->shop->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1; /* a shop on the map sells; a new one waits (#1767) */
    G_AddStock(f->shop);
    G_GetStock(f->shop)->item_slots = G_GetStock(f->shop)->unit_slots = 11;
    gi.LinkEntity(f->shop);
    f->near = sale_creep(0, -400);
    f->far = sale_creep(0, 700);
    level.time += 3001; /* past the shop's start delay, which matures after its moment (#1767) */
}

static void sale_camp_done(saleCamp_t *f) {
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f->misc;
    G_SetTimeOfDay(f->hour);
    G_UpdateTimeOfDay();
    reset_entities(); setup_test_world();
}

static bool sale_attacks(edict_t const *creep, edict_t const *target) {
    return creep->goalentity == target && creep->currentmove && creep->currentmove->proc == CAbilityAttack &&
        creep->orders->creep_guard_phase == CREEP_GUARD_COMBAT && !G_UnitIsSleeping(creep);
}

static bool sale_undisturbed(edict_t const *creep) {
    return !creep->goalentity && creep->orders->creep_guard_phase == CREEP_GUARD_IDLE && G_UnitIsSleeping(creep);
}

TEST(wc3_sale_aggro, unit_sale_wakes_the_guards_in_range_onto_the_buyer) {
    saleCamp_t f;
    sale_camp(&f, false);
    T_ASSERT(G_UnitIsSleeping(f.near));
    T_ASSERT(G_UnitIsSleeping(f.far));
    T_ASSERT(G_ShopPurchaseUnit(f.player, f.shop, MAKEFOURCC('n','m','e','r')));
    T_ASSERT(sale_attacks(f.near, f.buyer));  /* anchored 400 from the shop, inside UnitSaleAggroRange (600) */
    T_ASSERT(sale_undisturbed(f.far));        /* anchored 700 from it */
    sale_camp_done(&f);
}

TEST(wc3_sale_aggro, item_sale_is_silent_until_the_map_gives_it_a_range) {
    saleCamp_t f;
    sale_camp(&f, true);
    T_ASSERT(G_ShopPurchaseItem(f.player, f.shop, MAKEFOURCC('s','p','r','o')));
    T_ASSERT(sale_undisturbed(f.near)); /* ItemSaleAggroRange is 0 in stock data */
    T_ASSERT(sale_undisturbed(f.far));
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, "[Misc]\nItemSaleAggroRange=500\n"));
    T_ASSERT(G_ShopPurchaseItem(f.player, f.shop, MAKEFOURCC('s','p','r','o')));
    T_ASSERT(sale_attacks(f.near, f.buyer));
    T_ASSERT(sale_undisturbed(f.far));
    sale_camp_done(&f);
}

TEST(wc3_sale_aggro, unit_sale_range_is_the_maps_to_override) {
    saleCamp_t f;
    sale_camp(&f, false);
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, "[Misc]\nUnitSaleAggroRange=0\n"));
    T_ASSERT(G_ShopPurchaseUnit(f.player, f.shop, MAKEFOURCC('n','m','e','r')));
    T_ASSERT(sale_undisturbed(f.near));
    T_ASSERT(sale_undisturbed(f.far));
    sale_camp_done(&f);
}

#endif
