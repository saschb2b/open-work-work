/*
 * g_bot_items.c -- when a computer's units look at what they carry (#1651, #1652, #1653).
 *
 * 1.29.2 has no pass over the packs. Each item waits for its own moments: the damage its carrier takes, the notice that an
 * enemy has struck the carrier or a friend near it, a clock that starts as the item comes into the pack, and enemies that
 * come within reach. What it asks then stands in g_bot_item_rules.c. Ours went over every pack once a second and used
 * whatever suited a fight, so a lone Hero read its scrolls and nobody ever read one for a friend.
 */
#include "ai/bot_items.h"
#include "ai/bot_hit.h"
#include "ai/bot_notice.h"
#include "ai/bot_units.h"
#include "skills/s_ai_cast.h"
#include "skills/s_skills.h"

#define BOT_PICKUP_MS 1000 // ms; 1.29.2 sends its idle Hero for an item on a 1 s tick (#869)
#define BOT_PICKUP_RADIUS 1000.0f // world units past the Hero's edge; 1.29.2's took one 1030 away and left one at 1050 (#869)

/* Orders the item at `target`, or at its place if the item asks for a point. False while the player's last such order is
 * too fresh, for one the carrier does not see and for a use the item refuses. */
bool G_BotUseAt(botUse_t const *use, edict_t *target) {
    spellTarget_t const at = { .type = SPELL_TARGET_UNIT, .entity = target };
    spellTarget_t const on = { .type = SPELL_TARGET_POINT, .point = target->s.origin2 };
    if (!G_BotMayAim(use->unit, target)) return false;
    if (!G_OrderUseItem(use->unit, use->item, &at) && !G_OrderUseItem(use->unit, use->item, &on)) return false;
    G_BotAimed(use->unit, target);
    return true;
}

static bool item_watch(botUse_t *use, botItemRule_t const *rule) {
    botWatch_t const watch = { .unit = use->unit, .since = G_ItemState(use->item)->taken,
        .reach = rule->reach + (rule->ranged ? S_SpellRange(use->code, 1) : 0.0f) };
    if (!G_BotLooks(watch.since)) return false;
    G_BotWatched();
    use->mate = use->unit, use->came = true;
    FILTER_BOT_UNITS(foe, foe->inuse && S_SpellIsEnemy(use->unit, foe) && S_SpellIsAliveTarget(foe) && !G_IsDeferredFree(foe) &&
                     G_BotFoeCame(&watch, foe)) {
        use->enemy = foe;
        if (rule->asks[BOT_ASK_CAME](use)) return true;
    }
    return false;
}

/* Puts one kind of question to one item. */
static bool item_ask(botUse_t *use, botAsk_t ask) {
    botItemRule_t const *rule = G_BotItemRule(use->code);
    if (!rule || !rule->asks[ask]) return false;
    uint32_t const age = level.time - G_ItemState(use->item)->taken;
    if (ask == BOT_ASK_SCAN && (!age || age % rule->beat >= FRAMETIME)) return false;
    return ask == BOT_ASK_CAME ? item_watch(use, rule) : rule->asks[ask](use);
}

/* Whether the item still lies in one of the unit's usable slots. */
static bool item_carried(edict_t *unit, edict_t *item, uint32_t serial) {
    item_t const *state = item->inuse && item->serial == serial && !G_IsDeferredFree(item) ? G_ItemState(item) : NULL;
    if (!state || state->carrier != unit || state->inventory_slot < 0) return false;
    return (uint32_t)state->inventory_slot < G_InventoryCapacity(unit) && G_InventoryItem(unit, state->inventory_slot) == item;
}

static bool item_unit_same(edict_t const *unit, uint32_t serial) { return unit->inuse && unit->serial == serial && !G_IsDeferredFree(unit); }

/* Asks the whole pack, the newest pickup first (#1651), and tells whether one was used. A use can run a map's triggers and
 * changes what the next one finds, so the identities are taken down before the first and looked at again before each. */
static bool items_ask(edict_t *unit, edict_t *enemy, edict_t *mate, botAsk_t ask) {
    struct { edict_t *item; uint32_t serial; } pack[MAX_INVENTORY];
    uint32_t const cap = MIN(G_InventoryCapacity(unit), MAX_INVENTORY), owner = unit->s.player, serial = unit->serial;
    uint32_t const foe = enemy ? enemy->serial : 0, need = mate ? mate->serial : 0;
    uint32_t count = 0, seen = 0;
    bool used = false;
    if (!G_InventoryCanUseItems(unit) || G_BotReadingPortal(unit)) return false;
    FOR_LOOP(i, MAX_INVENTORY) {
        uint32_t const entry = unit->inventory->pickup_order[i];
        if (!entry || entry > cap || (seen & (1u << (entry - 1)))) continue;
        seen |= 1u << (entry - 1);
        edict_t *item = G_InventoryItem(unit, entry - 1);
        if (!item || !item_carried(unit, item, item->serial)) continue;
        pack[count].item = item;
        pack[count++].serial = item->serial;
    }
    FOR_LOOP(i, count) {
        if (!G_BotUnitAlive(unit) || !item_unit_same(unit, serial) || unit->s.player != owner) return used;
        if ((enemy && !item_unit_same(enemy, foe)) || (mate && !item_unit_same(mate, need))) return used;
        if (!item_carried(unit, pack[i].item, pack[i].serial)) continue;
        botUse_t use = { .unit = unit, .item = pack[i].item, .enemy = enemy, .mate = mate, .code = G_ItemUseCode(pack[i].item) };
        used |= use.code && item_ask(&use, ask);
    }
    return used;
}

/* Whether an AI script runs does not count: 1.29.2 marks each unit of a slot that a computer plays (0xab4550), and without
 * its StartMeleeAI ai-item-rules.j saw the same uses. Ours left such a player's packs alone. */
static bool items_of_bot(edict_t *unit) { return unit->inventory && S_UnitIsComputers(unit) && G_BotUnitAlive(unit); }

/* An enemy has struck `mate`, who has called this unit or is it, or its captain goes at him. */
void G_BotItemsTold(edict_t *unit, edict_t *enemy, edict_t *mate) {
    if (items_of_bot(unit) && enemy && enemy->inuse && (enemy->svflags & SVF_MONSTER)) items_ask(unit, enemy, mate, BOT_ASK_TOLD);
}

/* A computer's unit takes damage from `attacker`, before it is dealt: the damage event reads the life that a potion gave
 * (#580). The items are told of the enemy first, then those that wait for a hit have their turn (0x667910). Its spells
 * come after them (S_AIHit). */
void G_BotUnitHit(edict_t *unit, edict_t *attacker) {
    G_BotItemsTold(unit, attacker, unit);
    if (items_of_bot(unit)) items_ask(unit, attacker, unit, BOT_ASK_HIT);
}

static edict_t *bot_nearest_item(edict_t *hero) {
    edict_t *best = NULL;
    int32_t best_priority = INT32_MIN;
    float best_distance = 0.0f;
    bool const full = G_FindFreeInventorySlot(hero) < 0;
    FILTER_EDICTS(item, item->inuse) {
        item_t const *rec = G_ItemState(item);
        if (!rec || !rec->in_world) continue;
        ItemData_t const *data = G_ItemData(item->class_id);
        float distance = Vector2_distance(&hero->s.origin2, &item->s.origin2);
        /* Fix: the reach was 600 from the hero's centre; 1.29.2's idle Mountain King went for an item 1030 away and
         * left one 1050 away, 1000 past his collision of 32 (#869). */
        if (!data || distance > BOT_PICKUP_RADIUS + MAX(0.0f, hero->collision) || !G_CanPickupItem(hero, item))
            continue;
        /* Fix: a full inventory kept the hero from every item. A tome or rune is used up where it is picked up
         * and needs no slot; only an item that would be carried does. */
        if (full && !G_ItemTypeUsedOnAcquire(hero, item->class_id, item->data.ItemData)) continue;
        if (!best || data->prio > best_priority ||
            (data->prio == best_priority && distance < best_distance) ||
            (data->prio == best_priority && distance == best_distance && item->s.number < best->s.number)) {
            best = item; best_priority = data->prio; best_distance = distance;
        }
    }
    return best;
}

/* SetHeroesTakeItems: a Hero with nothing to fight goes for what lies near it, the highest ItemData.prio first. */
static void bot_pick_up(edict_t *hero) {
    if (G_BotReadingPortal(hero) || unit_affectingcombat(hero)) return;
    edict_t *item = bot_nearest_item(hero);
    if (!item || (hero->currentmove && hero->currentmove->proc == CAbilityInventory && hero->goalentity == item)) return;
    G_OrderPickupItem(hero, item);
}

void G_BotPickupTick(bot_t *bot) {
    uint32_t const player = PLAYER_NUM(bot->player);
    if (!(bot->flags & BOT_HEROES_TAKE_ITEM) || level.time % BOT_PICKUP_MS >= FRAMETIME) return;
    FILTER_BOT_UNITS(hero, hero->inuse && hero->s.player == player && G_BotUnitAlive(hero) && G_UnitIsHero(hero)) bot_pick_up(hero);
}

/* The clocks and the watches of all items that computers' units carry, then the watches of their spells and the creeps'. */
bool G_BotItemsTick(void) {
    bool used = false;
    FILTER_BOT_UNITS(unit, unit->inuse && items_of_bot(unit)) {
        used |= items_ask(unit, NULL, NULL, BOT_ASK_SCAN);
        if (items_of_bot(unit)) used |= items_ask(unit, NULL, NULL, BOT_ASK_CAME);
    }
    used |= S_AIWatchTick();
    G_BotNoticeFrame();
    return used;
}
