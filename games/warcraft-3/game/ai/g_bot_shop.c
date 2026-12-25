/*
 * g_bot_shop.c -- what a computer's Hero buys (#1575).
 *
 * In 1.29.2 a shop looks every two seconds who has come into its reach. A Hero becomes its customer then, buys the first
 * thing of a fixed list that it lacks, and buys nothing more until it has left and come back (0xbb8370, 0xbb7bc0). Ours
 * bought whatever item had the highest ItemData priority, again and again, as long as the Hero stood there.
 */
#include "ai/bot_enemy.h"
#include "ai/bot_items.h"
#include "ai/bot_units.h"
#include "skills/s_skills.h"
#include "units/stock.h"

#define BOT_SHOP_MS 2000 // ms between two looks of a shop, counted from its own beginning (ai-item-rules.j)
#define BOT_VISITS 32 // customers of one player at a time, each at another shop
#define BOT_WARE_RADIUS 600.0f // world units to the edge of a wounded friend; what a Scroll of Regeneration reaches
#define BOT_WARE_MANA 100.0f // mana missing, from which on a mana potion is bought; for Clarity also the most that is left

/* One thing a Hero buys. `amount` and `count`: hit points missing and how many friends miss them. */
typedef struct botWare_s {
    uint32_t item;
    bool (*wants)(edict_t *hero, struct botWare_s const *ware);
    float amount;
    uint8_t count;
} botWare_t;

/* The customer of a shop, by player. Not saved: a computer that has not looked round in the last frame, after a load or a
 * pause, takes those who stand in a shop's reach for old customers. */
typedef struct { edict_t *shop, *hero; uint32_t shop_serial, hero_serial; } botVisit_t;
static botVisit_t bot_visits[MAX_PLAYERS][BOT_VISITS];
static uint32_t bot_visit_seen[MAX_PLAYERS], bot_visit_quiet[MAX_PLAYERS];

/* Living creatures of its own or an ally's round the Hero, out of a fight as it is itself, who miss so much life. */
static bool ware_heals(edict_t *hero, botWare_t const *ware) {
    uint32_t hurt = 0;
    if (S_UnitAttackTarget(hero)) return false;
    FILTER_BOT_UNITS(unit, unit->inuse && unit->s.player < PLAYER_NEUTRAL_AGGRESSIVE && !S_SpellIsEnemy(hero, unit) && S_SpellIsAliveTarget(unit) &&
                     !(unit->aiflags & AI_ILLUSION) && !G_UnitIsStructure(unit) && !G_UnitIsMechanical(unit) &&
                     S_SpellInArea(unit, &hero->s.origin2, BOT_WARE_RADIUS) && !S_UnitAttackTarget(unit))
        hurt += G_BotUnitMisses(unit, ware->amount, 0.0f);
    return hurt >= ware->count;
}

/* An orb lets one strike at the air who could not. */
static bool ware_reaches_air(edict_t *hero, botWare_t const *ware) { (void)ware; return unit_has_attack(hero) && !S_UnitWeaponsHitAir(hero); }
static bool ware_young(edict_t *hero, botWare_t const *ware) { (void)ware; return G_BotUnitLevel(hero) < 3; }
static bool ware_mana(edict_t *hero, botWare_t const *ware) { (void)ware; return hero->mana.max_value - hero->mana.value >= BOT_WARE_MANA; }

static bool ware_clarity(edict_t *hero, botWare_t const *ware) {
    return !S_UnitAttackTarget(hero) && hero->mana.value <= BOT_WARE_MANA && ware_mana(hero, ware);
}

/* In the order of the program. Neither ItemData.prio nor the price has a say. */
static botWare_t const bot_wares[] = {
    { MAKEFOURCC('s','r','e','g'), ware_heals, 150.0f, 3 }, /* Scroll of Regeneration */
    { MAKEFOURCC('h','s','l','v'), ware_heals, 300.0f, 1 }, /* Healing Salve */
    { MAKEFOURCC('s','t','w','p') }, /* Scroll of Town Portal */
    { MAKEFOURCC('o','f','i','r'), ware_reaches_air }, /* Orb of Fire */
    { MAKEFOURCC('o','l','i','2'), ware_reaches_air }, /* Orb of Lightning */
    { MAKEFOURCC('o','v','e','n'), ware_reaches_air }, /* Orb of Venom */
    { MAKEFOURCC('o','c','o','r'), ware_reaches_air }, /* Orb of Corruption */
    { MAKEFOURCC('r','n','e','c'), ware_young }, /* Rod of Necromancy */
    { MAKEFOURCC('p','h','e','a') }, /* Potion of Healing */
    { MAKEFOURCC('p','m','a','n'), ware_mana }, /* Potion of Mana */
    { MAKEFOURCC('p','l','c','l'), ware_clarity }, /* Lesser Clarity Potion */
};

static bool shop_hero_carries(edict_t const *hero, uint32_t item_id) {
    FOR_LOOP(slot, G_InventoryCapacity(hero)) {
        edict_t const *item = G_InventoryItem(hero, slot);
        if (item && item->class_id == item_id) return true;
    }
    return false;
}

static void bot_shop_buy(bot_t const *bot, edict_t *shop, edict_t *hero) {
    edict_t *clent = G_GetPlayerEntityByNumber(PLAYER_NUM(bot->player));
    FOR_LOOP(i, sizeof(bot_wares) / sizeof(*bot_wares)) {
        botWare_t const *ware = bot_wares + i;
        if (shop_hero_carries(hero, ware->item) || (ware->wants && !ware->wants(hero, ware))) continue;
        if (G_ShopPurchaseItemFor(clent, shop, hero, ware->item)) return;
    }
}

static bool shop_customer_stays(botVisit_t const *visit) {
    return visit->hero->serial == visit->hero_serial && G_BotUnitAlive(visit->hero) && G_ShopServes(visit->shop, visit->hero);
}

/* A shop's look round. Its customer stays one while he is there. A look that finds him gone serves nobody: the second Hero
 * of 1.29.2 bought at 12 s, though the first had left before 10 s. */
static void bot_shop_look(bot_t const *bot, edict_t *shop) {
    uint32_t const player = PLAYER_NUM(bot->player);
    botVisit_t *visit = NULL;
    FOR_LOOP(i, BOT_VISITS) {
        botVisit_t *it = bot_visits[player] + i;
        if (it->shop && (!it->shop->inuse || it->shop->serial != it->shop_serial)) it->shop = NULL;
        if (it->shop == shop) {
            if (!shop_customer_stays(it)) it->shop = NULL;
            return;
        }
        if (!it->shop && !visit) visit = it;
    }
    if (!visit) return;
    FILTER_BOT_UNITS(hero, hero->inuse && hero->s.player == player && G_UnitIsHero(hero) && !(hero->aiflags & AI_ILLUSION) &&
                     G_BotUnitAlive(hero) && G_ShopServes(shop, hero)) {
        *visit = (botVisit_t){ .shop = shop, .hero = hero, .shop_serial = shop->serial, .hero_serial = hero->serial };
        if ((bot->flags & BOT_HEROES_BUY_ITEMS) && level.time >= bot_visit_quiet[player]) bot_shop_buy(bot, shop, hero);
        return;
    }
}

/* The first look comes two seconds after the shop itself: a Hero beside a new Arcane Vault bought at 2.003 s. */
static bool shop_looks(edict_t const *shop) {
    uint32_t const age = level.time - shop->spawn_time;
    return age && age % BOT_SHOP_MS < FRAMETIME;
}

void G_BotShopsTick(bot_t *bot) {
    uint32_t const player = PLAYER_NUM(bot->player);
    edict_t *clent = G_GetPlayerEntityByNumber(player);
    if (!bot_visit_seen[player] || level.time - bot_visit_seen[player] > FRAMETIME)
        bot_visit_quiet[player] = level.time > BOT_SHOP_MS ? level.time + BOT_SHOP_MS : 0;
    bot_visit_seen[player] = level.time;
    FILTER_BOT_UNITS(shop, shop->inuse && shop_looks(shop) && G_CanUseItemShop(clent->client, shop)) bot_shop_look(bot, shop);
}

void G_BotShopsReset(void) { memset(bot_visits, 0, sizeof(bot_visits)), memset(bot_visit_seen, 0, sizeof(bot_visit_seen)); }
