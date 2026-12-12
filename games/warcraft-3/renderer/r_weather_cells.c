/*
 * r_weather_cells.c - retail 1.29.2's weather emitter grid (CWeatherArea, CWeatherEmitter), reconstructed from the
 * hash-checked Warcraft III.exe (docs/games/warcraft-3/weather.md, Retail Weather Cells). GL-free bookkeeping: which
 * emitter each 512-unit cell holds, its references and whether it is on. r_weather.c owns the grid and draws from it.
 */
#include "r_weather_local.h"

/* Retail's emitter category from a rawcode's first letter (VA 0x0076ea70): rain, snow, fog and wind share one slot,
 * every other letter (LRaa's rays, MEds) shares the last. MAKEFOURCC keeps the first letter in the low byte. */
static uint32_t R_WeatherCategory(uint32_t effect_id) {
    switch (effect_id & 0xff) {
    case 'R': return 0;
    case 'S': return 1;
    case 'F': case 'W': return 2;
    default: return 3;
    }
}

/* Lay the grid over a terrain extent as retail does when a map loads (VA 0x00764160): int(span / 512) + 1 cells on
 * each axis from the minimum corner, every slot empty. */
bool R_WeatherGridReset(weatherGrid_t *grid, box2_t const *extent) {
    uint32_t count;

    R_WeatherGridFree(grid);
    if (!extent || extent->max.x < extent->min.x || extent->max.y < extent->min.y) return false;
    grid->extent = *extent;
    grid->width = (uint32_t)((extent->max.x - extent->min.x) / WEATHER_CELL_SIZE) + 1;
    grid->height = (uint32_t)((extent->max.y - extent->min.y) / WEATHER_CELL_SIZE) + 1;
    count = grid->width * grid->height * WEATHER_CATEGORY_COUNT;
    grid->slots = ri.MemAlloc(sizeof(*grid->slots) * count);
    if (!grid->slots) {
        fprintf(stderr, "R_WeatherGridReset: unable to allocate %ux%u weather cells\n", grid->width, grid->height);
        grid->width = grid->height = 0;
        return false;
    }
    memset(grid->slots, 0, sizeof(*grid->slots) * count);
    return true;
}

void R_WeatherGridFree(weatherGrid_t *grid) {
    if (grid->slots) ri.MemFree(grid->slots);
    memset(grid, 0, sizeof(*grid));
}

/* The cells a rectangle covers once clamped to the grid's extent, as AddWeatherEffect clamps and indexes it
 * (VA 0x00763af0, 0x00763cf0): truncated cell indices, both ends inclusive, so a rectangle ending on a cell's edge
 * still covers that cell. */
bool R_WeatherGridRange(weatherGrid_t const *grid, box2_t const *rect, weatherCells_t *out) {
    box2_t const *e = &grid->extent;
    float x0, y0, x1, y1;

    if (!grid->slots || !rect) return false;
    x0 = MIN(MAX(rect->min.x, e->min.x), e->max.x) - e->min.x;
    y0 = MIN(MAX(rect->min.y, e->min.y), e->max.y) - e->min.y;
    x1 = MIN(MAX(rect->max.x, e->min.x), e->max.x) - e->min.x;
    y1 = MIN(MAX(rect->max.y, e->min.y), e->max.y) - e->min.y;
    *out = (weatherCells_t){
        .x0 = (uint32_t)(x0 / WEATHER_CELL_SIZE), .y0 = (uint32_t)(y0 / WEATHER_CELL_SIZE),
        .x1 = MIN((uint32_t)(x1 / WEATHER_CELL_SIZE), grid->width - 1),
        .y1 = MIN((uint32_t)(y1 / WEATHER_CELL_SIZE), grid->height - 1),
    };
    return out->x0 <= out->x1 && out->y0 <= out->y1;
}

/* The WEATHER_CATEGORY_COUNT slots of one cell. */
weatherEmitter_t *R_WeatherGridCell(weatherGrid_t const *grid, uint32_t x, uint32_t y) {
    return grid->slots + (y * grid->width + x) * WEATHER_CATEGORY_COUNT;
}

box2_t R_WeatherGridCellBounds(weatherGrid_t const *grid, uint32_t x, uint32_t y) {
    vec2_t min = { grid->extent.min.x + x * WEATHER_CELL_SIZE, grid->extent.min.y + y * WEATHER_CELL_SIZE };
    return (box2_t){ min, { min.x + WEATHER_CELL_SIZE, min.y + WEATHER_CELL_SIZE } };
}

/* AddWeatherEffect: every covered cell's slot of the effect's category gains a reference, and an empty slot becomes
 * a new, disabled emitter of the effect's row (VA 0x00795670). */
void R_WeatherGridJoin(weatherGrid_t *grid, renderWeatherEffect_t *effect) {
    uint32_t category = R_WeatherCategory(effect->effect_id);

    if (!R_WeatherGridRange(grid, &effect->bounds, &effect->cells)) return;
    effect->joined = true;
    for (uint32_t y = effect->cells.y0; y <= effect->cells.y1; y++)
        for (uint32_t x = effect->cells.x0; x <= effect->cells.x1; x++) {
            weatherEmitter_t *slot = R_WeatherGridCell(grid, x, y) + category;
            if (!slot->refs)
                *slot = (weatherEmitter_t){ .effect_id = effect->effect_id, .handle = effect->handle,
                    .art = effect->art, .texture = effect->texture };
            slot->refs++;
        }
}

/* EnableWeatherEffect: switches only the emitters this rawcode created in the covered cells (VA 0x00795ad0). */
void R_WeatherGridEnable(weatherGrid_t *grid, renderWeatherEffect_t const *effect, bool enabled) {
    uint32_t category = R_WeatherCategory(effect->effect_id);

    if (!effect->joined) return;
    for (uint32_t y = effect->cells.y0; y <= effect->cells.y1; y++)
        for (uint32_t x = effect->cells.x0; x <= effect->cells.x1; x++) {
            weatherEmitter_t *slot = R_WeatherGridCell(grid, x, y) + category;
            if (slot->refs && slot->effect_id == effect->effect_id) slot->enabled = enabled;
        }
}

/* RemoveWeatherEffect: an emitter this rawcode created loses one reference and goes when none is left; another
 * rawcode's emitter keeps the reference this effect added to it (VA 0x007959b0). */
void R_WeatherGridLeave(weatherGrid_t *grid, renderWeatherEffect_t *effect) {
    uint32_t category = R_WeatherCategory(effect->effect_id);

    if (!effect->joined) return;
    effect->joined = false;
    for (uint32_t y = effect->cells.y0; y <= effect->cells.y1; y++)
        for (uint32_t x = effect->cells.x0; x <= effect->cells.x1; x++) {
            weatherEmitter_t *slot = R_WeatherGridCell(grid, x, y) + category;
            if (slot->refs && slot->effect_id == effect->effect_id && !--slot->refs)
                memset(slot, 0, sizeof(*slot));
        }
}
