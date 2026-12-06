#include "r_camera_height.h"

/* The box-filtered samples of columns x0 to x1, rows y0 to y1 (inclusive), from the source's heights as they are. */
static void R_FilterCameraHeights(cameraHeightBuild_t const *params, uint32_t const box[4]) {
    cameraHeightMap_t *map = params->map;
    float const step = params->radius * 2.0f / (params->samples - 1);
    for (uint32_t y = box[1]; y <= box[3]; y++) {
        for (uint32_t x = box[0]; x <= box[2]; x++) {
            float sum = 0.0f;
            uint32_t count = 0;
            FOR_LOOP(iy, params->samples) {
                /* Even kernels have no center tap; rounded offsets keep the footprint symmetric around the source cell. */
                int sy = (int)y + (int)lroundf(-(float)params->radius + iy * step);
                sy = MAX(0, MIN((int)params->height_count - 1, sy));
                FOR_LOOP(ix, params->samples) {
                    int sx = (int)x + (int)lroundf(-(float)params->radius + ix * step);
                    sx = MAX(0, MIN((int)params->width - 1, sx));
                    sum += params->get_height(params->data, (uint32_t)sx, (uint32_t)sy);
                    count++;
                }
            }
            map->samples[x + y * params->width] = sum / count;
        }
    }
}

/* Build a client-only box-filtered terrain source once per map; camera queries then remain a single bilinear lookup. */
void R_BuildCameraHeightMap(cameraHeightBuild_t const *params) {
    cameraHeightMap_t *map;

    if (!params || !params->map || !params->get_height || !params->width || !params->height_count ||
        params->samples < 2 || !params->cell_size)
        return;
    map = params->map;
    R_FreeCameraHeightMap(map);
    map->samples = ri.MemAlloc((long)((size_t)params->width * params->height_count * sizeof(*map->samples)));
    if (!map->samples) {
        fprintf(stderr, "Renderer camera height: failed to allocate %ux%u blurred samples\n",
                (unsigned)params->width, (unsigned)params->height_count);
        return;
    }
    map->width = params->width;
    map->height = params->height_count;
    map->origin = params->origin;
    map->cell_size = params->cell_size;
    R_FilterCameraHeights(params, (uint32_t const[4]){ 0, 0, params->width - 1, params->height_count - 1 });
}

/* The source's heights changed in columns cells[0] to cells[2], rows cells[1] to cells[3] (inclusive): only the
 * samples whose kernel reaches them are filtered again, as a map editor's brush needs on a large map. A map not built
 * for this source's size is built whole. */
void R_UpdateCameraHeightMap(cameraHeightBuild_t const *params, uint32_t const cells[4]) {
    cameraHeightMap_t const *map = params->map;
    uint32_t const r = params->radius;
    if (!map->samples || map->width != params->width || map->height != params->height_count) {
        R_BuildCameraHeightMap(params);
        return;
    }
    R_FilterCameraHeights(params, (uint32_t const[4]){ cells[0] > r ? cells[0] - r : 0, cells[1] > r ? cells[1] - r : 0,
        MIN(cells[2] + r, params->width - 1), MIN(cells[3] + r, params->height_count - 1) });
}

void R_FreeCameraHeightMap(cameraHeightMap_t *map) {
    if (!map) return;
    SAFE_DELETE(map->samples, ri.MemFree);
    map->width = map->height = 0;
}

float R_SampleCameraHeightMap(cameraHeightMap_t const *map, float x, float y) {
    float gx, gy, tx, ty, h0, h1;
    uint32_t x0, y0, x1, y1;

    if (!map || !map->samples || !map->width || !map->height || !map->cell_size) return 0.0f;
    gx = (x - map->origin.x) / map->cell_size; gy = (y - map->origin.y) / map->cell_size;
    gx = MAX(0.0f, MIN((float)map->width - 1.0f, gx)); gy = MAX(0.0f, MIN((float)map->height - 1.0f, gy));
    x0 = (uint32_t)floorf(gx); y0 = (uint32_t)floorf(gy); x1 = MIN(map->width - 1, x0 + 1); y1 = MIN(map->height - 1, y0 + 1);
    tx = gx - x0; ty = gy - y0;
    h0 = LerpNumber(map->samples[x0 + y0 * map->width], map->samples[x1 + y0 * map->width], tx);
    h1 = LerpNumber(map->samples[x0 + y1 * map->width], map->samples[x1 + y1 * map->width], tx);
    return LerpNumber(h0, h1, ty);
}
