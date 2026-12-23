/* The right column of the info panel over an ally's building: the ally's name and economy, from SimpleInfoPanel.fdf's
 * SimpleInfoPanelIconAlly (#2947). In 1.29.2 every building of an ally who shares its sight with the player shows them
 * instead of the food it makes, with or without shared control; a unit never does, nor does a building of an ally
 * without shared sight, of an enemy or of a neutral player (tools/parity/probes/input-ally-panel.j). Ours showed the
 * food alone, and an ally's gold nowhere but in Team Resources. */
#include "hud_ally_panel.h"
#include "upkeep_notice.h"

/* The ally whose economy the unit's panel shows this player, or NULL. */
static gameClient_t *panel_ally(edict_t const *unit, gameClient_t const *viewer) {
    uint32_t const owner = unit->s.player;

    if (!viewer || owner == viewer->ps.number || owner >= PLAYER_NEUTRAL_AGGRESSIVE || !G_UnitIsStructure(unit) ||
        !G_PlayerTreatsPlayerAsAlly(viewer->ps.number, owner)) return NULL;
    return level.alliances[owner][viewer->ps.number] & (1u << ALLIANCE_SHARED_VISION) ? G_GetPlayerClientByNumber(owner) : NULL;
}

uint32_t HUD_AllyResourcesKey(edict_t const *unit, gameClient_t const *viewer) {
    gameClient_t *ally = panel_ally(unit, viewer);
    uint32_t key = 1;

    if (!ally) return 0;
    key = key * 31 + ally->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    key = key * 31 + ally->ps.stats[PLAYERSTATE_RESOURCE_LUMBER];
    key = key * 31 + ally->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED];
    return key * 31 + (uint32_t)G_GetEffectiveFoodCap(ally);
}

bool HUD_WriteAllyResources(edict_t const *unit, gameClient_t const *viewer) {
    gameClient_t *ally = panel_ally(unit, viewer);
    frameDef_t *block = hud.simple.SimpleInfoPanelIconAlly;
    int32_t cap;

    if (!ally || !block) return false;
    cap = G_GetEffectiveFoodCap(ally);
    /* No layout file places the block. Its gold icon lies at (0.4034, 0.5262) in 1.29.2. */
    UI_SetSize(block, 0.0866f, block->Height); /* to the panel's right edge */
    UI_SetPoint(block, FRAMEPOINT_TOPLEFT, hud.simple.SimpleInfoPanelUnitDetail, FRAMEPOINT_TOPLEFT, 0.0934f, -0.0292f);
    UI_SetText(hud.simple.InfoPanelIconAllyTitle, "%s", ally->jass.name[0] ? ally->jass.name : ally->ps.name);
    UI_SetText(hud.simple.InfoPanelIconAllyGoldValue, "%u", (unsigned)ally->ps.stats[PLAYERSTATE_RESOURCE_GOLD]);
    UI_SetText(hud.simple.InfoPanelIconAllyWoodValue, "%u", (unsigned)ally->ps.stats[PLAYERSTATE_RESOURCE_LUMBER]);
    /* Without any food made the used food stands alone, as in the resource bar. */
    if (cap) UI_SetText(hud.simple.InfoPanelIconAllyFoodValue, "%u/%d", (unsigned)ally->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], cap);
    else UI_SetText(hud.simple.InfoPanelIconAllyFoodValue, "%u", (unsigned)ally->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED]);
    UI_SetText(hud.simple.InfoPanelIconAllyUpkeep, "%s", UI_UpkeepLabel(G_GetPlayerUpkeepTier(ally)));
    UI_WriteFrameWithChildren(block, &hud.bottom);
    return true;
}
