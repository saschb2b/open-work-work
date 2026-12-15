#include "ai/bot_salve.h"
#include "skills/s_skills.h"

#define BOT_SALVE_MS 2000 // ms between successive self-target orders by isolated computer Peasants (#1654)
#define BOT_SALVE_LIFE 200.0f // hit points remaining, inclusive, on a 370-life carrier
#define BOT_SALVE_WOUND 50.0f // hit points missing, inclusive, on a 220-life carrier

/* #1654: the Hero scan skipped these carriers. Retail treated one every two seconds, each targeting itself.
 * The ordinary item order checks cooldown and targeting and applies the map's own healing amount. */
void G_BotUpdateSalves(player_t *player) {
    if (!level.framenum || (uint64_t)level.framenum * FRAMETIME % BOT_SALVE_MS >= FRAMETIME) return;
    FILTER_EDICTS(unit, unit->s.player == PLAYER_NUM(player) && unit->inventory && G_BotUnitAlive(unit)) {
        if (unit->health.value > BOT_SALVE_LIFE || unit->health.max_value - unit->health.value < BOT_SALVE_WOUND ||
            G_UnitIsHero(unit) || !G_InventoryCanUseItems(unit) || unit_affectingcombat(unit) ||
            G_BotReadingPortal(unit) || G_BotUnderItem(unit, 0)) continue;
        FOR_LOOP(slot, G_InventoryCapacity(unit)) {
            edict_t *item = G_InventoryItem(unit, slot);
            spellTarget_t const aim = { .type = SPELL_TARGET_UNIT, .entity = unit };
            if (G_ItemUseCode(item) != MAKEFOURCC('A','I','r','l') || G_BotHostileNear(player, unit, false)) continue;
            if (G_OrderUseItem(unit, item, &aim)) return;
        }
    }
}
