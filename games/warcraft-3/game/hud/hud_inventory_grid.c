/*
 * hud_inventory_grid.c — where each inventory button sits on the console (docs/games/warcraft-3/inventory-size.md).
 *
 * Six slots or fewer keep 1.29.2's two columns of three bays, the sockets the console art paints. A custom map's
 * larger inventory (OwwSetUnitInventorySize, #2141) lays its slots out in three columns inside the same block, row by
 * row as retail numbers them: three rows for seven to nine slots, four for ten to twelve. No FDF names these native
 * buttons, so the values are inline (ui.md).
 */
#include "hud_local.h"

invSlotRect_t HUD_InventorySlotRect(uint32_t slot, uint32_t capacity) {
    /* The classic block: two 0.03125 bays, 0.04 apart across and 0.038125 down, from the first bay's top left. The icons
     * of 1.29.2 at 1600x1200 (input-card-grid.j, #2948), which fill the bay; the bays were 0.033 and the icons 0.0305. */
    float const bay = 0.03125f, across = 0.04f, down = 0.038125f;
    float const x0 = 0.51625f, y0 = 0.488125f, w = across + bay, h = 2.0f * down + bay;
    uint32_t const rows = (capacity + 2) / 3;
    float cw, ch, size;

    if (capacity <= CLASSIC_INVENTORY)
        return (invSlotRect_t){ x0 + (float)(slot % 2) * across, y0 + (float)(slot / 2) * down, bay };
    /* Square cells, 0.002 apart: 0.022 a side (about 40 pixels at 1080p), two thirds of a classic bay. */
    cw = w / 3.0f; ch = h / (float)rows; size = MIN(cw, ch) - 0.002f;
    return (invSlotRect_t){ x0 + (float)(slot % 3) * cw + (cw - size) * 0.5f,
                            y0 + (float)(slot / 3) * ch + (ch - size) * 0.5f, size };
}
