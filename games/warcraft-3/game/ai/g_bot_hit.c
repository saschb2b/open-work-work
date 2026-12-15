#include "ai/bot_hit.h"
#include "skills/s_skills.h"

/* #1651: the one-second scan wasted Invisibility beside a paused enemy. A hostile hit from beyond
 * the old 800 range also triggered it below a third of life, even when the hit itself crossed no threshold. */
static bool bot_hit_wants_item(edict_t *unit, edict_t const *item, uint32_t enemy) {
    uint32_t const code = G_ItemUseCode(item);
    if (!code) return false;
    if (G_AbilityCode(code) != MAKEFOURCC('A','I','v','i')) return G_BotWantsHitRestore(unit, item);
    return G_UnitIsHero(unit) && unit->health.value < unit->health.max_value * BOT_FLEE_HERO_FRACTION &&
        !S_UnitInvulnerable(unit) && !S_UnitIsInvisibleToPlayer(unit, enemy);
}

/* Each drink changes the next item's eligibility. Snapshot identities in acquisition order before callbacks. */
void G_BotUseHitItems(edict_t *unit, uint32_t enemy) {
    spellTarget_t const aim = { .type = SPELL_TARGET_NONE };
    struct { edict_t *item; uint32_t serial; } pending[MAX_INVENTORY];
    uint32_t count = 0, seen = 0;
    uint32_t const cap = MIN(G_InventoryCapacity(unit), MAX_INVENTORY);
    uint32_t const serial = unit->serial, owner = unit->s.player;
    FOR_LOOP(i, MAX_INVENTORY) {
        uint32_t const entry = unit->inventory->pickup_order[i];
        if (!entry || entry > cap || (seen & (1u << (entry - 1)))) continue;
        seen |= 1u << (entry - 1);
        edict_t *item = G_InventoryItem(unit, entry - 1);
        item_t const *state = G_ItemState(item);
        if (!state || state->carrier != unit || state->inventory_slot != (int32_t)(entry - 1)) continue;
        pending[count].item = item;
        pending[count++].serial = item->serial;
    }
    FOR_LOOP(i, count) {
        edict_t *item = pending[i].item;
        if (!G_BotUnitAlive(unit) || unit->serial != serial || unit->s.player != owner || G_IsDeferredFree(unit)) break;
        if (!item->inuse || item->serial != pending[i].serial || G_IsDeferredFree(item)) continue;
        item_t const *state = G_ItemState(item);
        if (!state || state->carrier != unit || state->inventory_slot < 0) continue;
        uint32_t const slot = (uint32_t)state->inventory_slot;
        if (slot >= G_InventoryCapacity(unit) || G_InventoryItem(unit, slot) != item) continue;
        if (bot_hit_wants_item(unit, item, enemy)) G_OrderUseItem(unit, item, &aim);
    }
}
