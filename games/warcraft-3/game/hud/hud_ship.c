#include "hud_ship.h"

/* Hidden passengers have no world snapshot. Track the health bytes the ship panel sent for each selection bit. */
static uint8_t ship_health[sizeof(uint32_t) * CHAR_BIT][MAX_CARGO];

bool HUD_IsTransportShip(edict_t const *unit) {
    return unit->class_id == MAKEFOURCC('o','b','o','t');
}

/* At 1024x768 the ship has 42x51 sockets starting near (397,649), spaced 49x58 pixels (#2433).
 * Wrap at five so the inventory never covers the last passengers. */
static vec2_t ship_position(uint32_t slot) {
    return (vec2_t){ .x = 0.310f + (slot % 5) * 0.038f, .y = 0.507f + (slot / 5) * 0.0455f };
}

void HUD_ShipSocket(uiFrame_t *frame, uint32_t slot) {
    vec2_t const pos = ship_position(slot);
    UI_SetFrameRect(frame, pos.x, pos.y, 0.033f, 0.040f);
}

/* Leave the lower strip of the socket for the passenger's life. */
void HUD_ShipPassenger(uiFrame_t *button, edict_t const *unit, uint32_t slot) {
    uiFrame_t bar = { .flags = { .type = FT_SIMPLESTATUSBAR }, .color = COLOR32_WHITE };
    vec2_t const pos = ship_position(slot);
    UI_SetFrameRect(button, pos.x + 0.003f, pos.y + 0.003f, 0.027f, 0.027f);
    UI_SetFrameRect(&bar, pos.x + 0.003f, pos.y + 0.031f, 0.027f, 0.003f);
    bar.flagsvalue |= UIFLAG_HEALTH_GRADIENT;
    bar.tex.index = GI_ImageIndex(&gi, "SimpleHpBarConsoleSmall");
    bar.value = BYTE2FLOAT(compress_stat(&unit->health));
    UI_WriteProxyFrame(&bar, NULL, 0);
}

/* Boarding and unloading already invalidate the panel. A carried unit can also heal without a roster change. */
bool HUD_ShipHealthChanged(gameClient_t *viewer, edict_t *unit) {
    if (!HUD_IsTransportShip(unit)) return false;
    uint8_t *sent = ship_health[__builtin_ctz(G_ClientViewBit(viewer))];
    cargo_t const *hold = G_GetCargo(unit);
    bool changed = false;
    FOR_LOOP(i, MAX_CARGO) {
        uint8_t hp = hold && viewer->ps.number == unit->s.player && i < hold->count ?
            compress_stat(&hold->units[i]->health) : 0;
        if (hp != sent[i]) changed = true;
        sent[i] = hp;
    }
    return changed;
}
