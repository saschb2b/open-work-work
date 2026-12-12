#ifndef wc3_r_weather_local_h
#define wc3_r_weather_local_h

/* Types shared by the weather renderer (r_weather.c: Weather.slk rows, sync, particles) and its retail emitter grid
 * (r_weather_cells.c). Nothing outside games/warcraft-3/renderer/ sees them. */

#include "renderer/r_local.h"

#define WEATHER_CELL_SIZE 512.0f // world units; retail 1.29.2's weather cell edge (DAT_010dd638), the grid emitters live on
#define WEATHER_CATEGORY_COUNT 4 // emitter slots per cell: rain, snow, fog/wind, everything else (VA 0x0076ea70)

/* One TerrainArt\Weather.slk row, loaded by r_weather.c's schema. Column names and units are the SLK's. */
typedef struct {
    uint32_t id;
    cstring_t name;
    cstring_t texDir;
    cstring_t texFile;
    uint32_t alphaMode;
    bool useFog;
    float height;
    float angleX;
    float angleY;
    float emissionRate;
    float lifespan;
    uint32_t particles; /* World Editor's column; retail 1.29.2's CWeatherDB never reads it, so nothing caps by it */
    float velocity;
    float acceleration;
    float variation;
    uint32_t rows;
    uint32_t columns;
    bool head;
    bool tail;
    float tailLength;
    float latitude;
    float longitude;
    float midTime;
    uint32_t redStart, greenStart, blueStart;
    uint32_t redMid, greenMid, blueMid;
    uint32_t redEnd, greenEnd, blueEnd;
    uint32_t alphaStart, alphaMid, alphaEnd;
    float scaleStart, scaleMid, scaleEnd;
    uint32_t headUVStart, headUVMid, headUVEnd;
    uint32_t tailUVStart, tailUVMid, tailUVEnd;
    cstring_t ambientSound;
    uint32_t version;
} w3WeatherArt_t;

/* The inclusive range of weather cells an effect's rectangle covers, fixed when the effect joins the grid. */
typedef struct {
    uint32_t x0, y0, x1, y1;
} weatherCells_t;

/* The renderer's copy of one server weather effect (wc3WeatherEffect_t), matched by handle across snapshots. The
 * effect draws nothing itself: joining the grid gives the cells it covers their emitters. */
typedef struct {
    bool inuse;
    bool enabled;
    bool joined;            /* its references are in weather_grid; cells holds where */
    uint32_t handle;
    uint32_t effect_id;
    box2_t bounds;
    weatherCells_t cells;
    w3WeatherArt_t const *art;
    texture_t const *texture;
    uint32_t seen;
} renderWeatherEffect_t;

/* One retail CWeatherEmitter: a cell's emitter for one category. The first effect of that category to cover the cell
 * creates it with its own row; later effects of the category only add a reference, and enabling or removing an
 * effect touches the emitter only where its rawcode is the one that created it (VA 0x00795670, 0x00795ad0,
 * 0x007959b0). The emitter outlives its creator while other references remain. */
typedef struct {
    uint32_t effect_id;     /* rawcode of the effect that created it; 0 while the slot is empty */
    uint32_t handle;        /* that effect's handle, tagged onto its particles */
    uint32_t refs;          /* effects of this category covering the cell */
    bool enabled;
    float accum;            /* fractional particles owed, in particles */
    w3WeatherArt_t const *art;
    texture_t const *texture;
} weatherEmitter_t;

/* Retail's CWeatherArea grid: 512-unit cells laid from the terrain's minimum corner over its whole extent, each
 * holding WEATHER_CATEGORY_COUNT emitter slots. Rebuilt when the terrain changes; owned by r_weather.c. */
typedef struct {
    box2_t extent;          /* the terrain's vertex grid in world units */
    uint32_t width, height; /* cells */
    weatherEmitter_t *slots; /* width * height * WEATHER_CATEGORY_COUNT */
} weatherGrid_t;

bool R_WeatherGridReset(weatherGrid_t *grid, box2_t const *extent);
void R_WeatherGridFree(weatherGrid_t *grid);
bool R_WeatherGridRange(weatherGrid_t const *grid, box2_t const *rect, weatherCells_t *out);
weatherEmitter_t *R_WeatherGridCell(weatherGrid_t const *grid, uint32_t x, uint32_t y);
box2_t R_WeatherGridCellBounds(weatherGrid_t const *grid, uint32_t x, uint32_t y);
void R_WeatherGridJoin(weatherGrid_t *grid, renderWeatherEffect_t *effect);
void R_WeatherGridEnable(weatherGrid_t *grid, renderWeatherEffect_t const *effect, bool enabled);
void R_WeatherGridLeave(weatherGrid_t *grid, renderWeatherEffect_t *effect);

#endif
