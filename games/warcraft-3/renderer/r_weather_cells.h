#ifndef wc3_r_weather_cells_h
#define wc3_r_weather_cells_h

#include "renderer/r_local.h"

/* Retail 1.29.2 tiles the terrain into 512-unit weather cells and gives each cell one emitter per weather category
 * (docs/games/warcraft-3/weather.md, Retail Weather Cells). */
#define WEATHER_CELL_SIZE 512.0f
#define WEATHER_CELL_CATEGORIES 4

typedef struct {
    int32_t x0, y0, x1, y1; /* inclusive cell indices */
} weatherCellRange_t;

bool R_WeatherGrid(box2_t *grid);
void R_WeatherCellRange(box2_t const *grid, box2_t const *rect, weatherCellRange_t *range);
box2_t R_WeatherCellRect(box2_t const *grid, int32_t x, int32_t y);
uint32_t R_WeatherCategory(uint32_t effect_id);
float R_WeatherCellHeight(box2_t const *grid, int32_t x, int32_t y);
float *R_WeatherCellAccumulator(box2_t const *grid, int32_t x, int32_t y, uint32_t category, uint32_t owner);
void R_WeatherCellsReset(void);

#endif
