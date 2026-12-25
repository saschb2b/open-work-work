#ifndef BOT_ITEMS_H
#define BOT_ITEMS_H

#include "g_local.h"

/* What a computer's units do with items: g_bot_items.c tells each item of the moments it waits for, g_bot_item_rules.c
 * holds what each class then asks, g_bot_shop.c buys (docs/games/warcraft-3/ai-item-rules.md). */

/* One question to one carried item. `enemy` gives the occasion: he has struck, the captain goes at him or he came near.
 * `mate` is the unit in need, the carrier itself at its own hit. A look round on the item's beat has neither. */
typedef struct {
    edict_t *unit, *item;
    edict_t *enemy, *mate;
    uint32_t code; // the item's ability
    bool came; // `enemy` has just come within the item's reach
} botUse_t;

typedef bool (*botRule_t)(botUse_t const *use); // whether it used the item

/* The moments of 1.29.2 at which an item is asked, in the order of botItemRule_t's `asks`. */
typedef enum {
    BOT_ASK_HIT, // the carrier takes damage, before it is dealt
    BOT_ASK_TOLD, // an enemy strikes it or a friend that calls it, or its captain takes him on
    BOT_ASK_SCAN, // every `beat` since it came into the pack
    BOT_ASK_CAME, // an enemy has come within `reach`
    BOT_ASK_COUNT,
} botAsk_t;

/* The rules of one AbilityData class (the `code` column), owned by g_bot_item_rules.c. An item without a row is never
 * used by a computer: it has no rule in 1.29.2 either. */
typedef struct {
    uint32_t kind;
    botRule_t asks[BOT_ASK_COUNT];
    uint16_t beat; // ms between two looks round
    float reach; // world units to an enemy's edge
    bool ranged; // `reach` lies beyond the item's own cast range
} botItemRule_t;

botItemRule_t const *G_BotItemRule(uint32_t code); // NULL for an item ability no computer uses
bool G_BotUnitMisses(edict_t const *unit, float life, float mana);
bool G_BotUseAt(botUse_t const *use, edict_t *target);
void G_BotItemsTold(edict_t *unit, edict_t *enemy, edict_t *mate);
bool G_BotItemsTick(void); // for all computers, once a frame; whether a unit used something
void G_BotPickupTick(bot_t *bot);
void G_BotShopsTick(bot_t *bot);
void G_BotItemsReset(void);
void G_BotShopsReset(void);

#endif
