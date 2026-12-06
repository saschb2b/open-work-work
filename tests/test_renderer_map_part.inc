/* test_renderer_map_part.inc - the map editor's brush stroke (_W3M_UpdateMapFilePart, docs/editor/terrain.md): part
 * of test_renderer_model.c, which includes it after the whole-file update's test for the renderer's statics. */

/* A file with the rectangle of vertices that changed: only those are read (a vertex changed outside it stays as
 * drawn until its own rectangle or the whole file comes), only their segments are marked, a ramp's midpoint follows
 * a neighbour changed beside it (the camera heights: test_renderer_trace.c). A rectangle off the map, an empty one
 * or another file is refused and the terrain stays. */
TEST(renderer_terrain, map_editor_brush_stroke_reads_only_its_rectangle) {
    enum { W = SEGMENT_SIZE * 2 + 1, H = SEGMENT_SIZE + 1 };
    uint32_t ground = MAKEFOURCC('L', 'd', 'r', 't'), size;
    war3map_t map = { .version = 11, .tileset = 'L', .grounds = &ground, .num_grounds = 1, .width = W, .height = H };
    war3map_t const *saved_world = tr.world;
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    map.vertices = test_alloc(W * H * sizeof(war3mapVertex_t));
    FOR_LOOP(i, W * H) ((war3mapVertex_t *)map.vertices)[i] = (war3mapVertex_t){ .accurate_height = 0x2000, .level = 2 };
    tr.world = &map;
    R_W3SetMapTerrainOffsets(&map);

    uint8_t *w3e = test_w3e_bytes(&(testW3e_t){ W, H, 'L', { ground }, 1 }, &size);
    uint8_t *verts = w3e + size - W * H * W3E_VERTEX_FILE_SIZE_V11;
    void const *drawn = map.vertices;
    T_ASSERT(_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 0, 0, W, H })); /* the same terrain */
    T_ASSERT(!w3_terrain_rebuild_pending && map.vertices == drawn);

    /* (40, 5), in the second segment, and (3, 3), in the first, are raised 100 units; the part names (40, 5) alone */
    uint16_t const raised = 0x2000 + 400;
    memcpy(verts + (40 + 5 * W) * W3E_VERTEX_FILE_SIZE_V11, &raised, 2);
    memcpy(verts + (3 + 3 * W) * W3E_VERTEX_FILE_SIZE_V11, &raised, 2);
    T_ASSERT(_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 40, 5, 1, 1 }));
    T_ASSERT(w3_terrain_rebuild_pending && map.vertices == drawn); /* read in place: no copy of the map */
    T_EQ(w3_terrain_dirty_segments[1], 1);
    T_EQ(w3_terrain_dirty_segments[0], 0);
    T_FEQ(R_W3TerrainHeightAtPoint(40 * TILE_SIZE, 5 * TILE_SIZE), 100.0f, 0.001f);
    T_FEQ(R_W3TerrainHeightAtPoint(3 * TILE_SIZE, 3 * TILE_SIZE), 0.0f, 0.001f); /* not in the rectangle: not read */
    /* the same part again changes nothing; the whole file brings (3, 3) */
    memset(w3_terrain_dirty_segments, 0, w3_terrain_segment_count), w3_terrain_rebuild_pending = false;
    T_ASSERT(_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 40, 5, 1, 1 }));
    T_ASSERT(!w3_terrain_rebuild_pending);
    T_ASSERT(_W3M_UpdateMapFile("war3map.w3e", w3e, size));
    T_EQ(w3_terrain_dirty_segments[0], 1);
    T_EQ(w3_terrain_dirty_segments[1], 0);
    T_FEQ(R_W3TerrainHeightAtPoint(3 * TILE_SIZE, 3 * TILE_SIZE), 100.0f, 0.001f);

    /* ramp flags on (9, 20) and (10, 20), level with (11, 20): no midpoint yet. Then (11, 20) alone becomes a ramp
     * vertex a layer up: its neighbour (10, 20), outside the rectangle, is the ramp's low end now and is marked. */
    FOR_LOOP(x, 2) verts[(9 + x + 20 * W) * W3E_VERTEX_FILE_SIZE_V11 + 4] = 0x10;
    T_ASSERT(_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 9, 20, 2, 1 }));
    T_EQ(GetWar3MapVertex(&map, 10, 20)->cliffVariation, 0);
    memset(w3_terrain_dirty_segments, 0, w3_terrain_segment_count), w3_terrain_rebuild_pending = false;
    verts[(11 + 20 * W) * W3E_VERTEX_FILE_SIZE_V11 + 4] = 0x10, verts[(11 + 20 * W) * W3E_VERTEX_FILE_SIZE_V11 + 6] = 0x03;
    T_ASSERT(_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 11, 20, 1, 1 }));
    T_EQ(GetWar3MapVertex(&map, 10, 20)->cliffVariation, 1);
    T_ASSERT(GetWar3MapVertex(&map, 11, 20)->level == 3 && w3_terrain_dirty_segments[0] == 1);
    T_EQ(w3_terrain_dirty_segments[1], 0);

    /* a vertex on the seam at x = 32 marks both segments; the map's last vertex is on it */
    memset(w3_terrain_dirty_segments, 0, w3_terrain_segment_count), w3_terrain_rebuild_pending = false;
    memcpy(verts + (SEGMENT_SIZE + 3 * W) * W3E_VERTEX_FILE_SIZE_V11, &raised, 2);
    memcpy(verts + (W - 1 + (H - 1) * W) * W3E_VERTEX_FILE_SIZE_V11, &raised, 2);
    T_ASSERT(_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, SEGMENT_SIZE, 3, 1, 1 }));
    T_ASSERT(w3_terrain_dirty_segments[0] == 1 && w3_terrain_dirty_segments[1] == 1);
    T_ASSERT(_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, W - 1, H - 1, 1, 1 }));
    T_FEQ(R_W3TerrainHeightAtPoint((W - 1) * TILE_SIZE, (H - 1) * TILE_SIZE), 100.0f, 0.001f);

    /* off the map, empty, cut short or another file: refused, the terrain as drawn */
    memset(w3_terrain_dirty_segments, 0, w3_terrain_segment_count), w3_terrain_rebuild_pending = false;
    memcpy(verts + (50 + 9 * W) * W3E_VERTEX_FILE_SIZE_V11, &raised, 2);
    T_ASSERT(!_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, W - 1, 9, 2, 1 }));
    T_ASSERT(!_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 50, H, 1, 1 }));
    T_ASSERT(!_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 50, 9, 0, 1 }));
    T_ASSERT(!_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size, 50, 9, 1, UINT32_MAX }));
    T_ASSERT(!_W3M_UpdateMapFilePart("war3map.w3e", &(mapFilePart_t){ w3e, size - 1, 50, 9, 1, 1 }));
    T_ASSERT(!_W3M_UpdateMapFilePart("war3map.shd", &(mapFilePart_t){ w3e, size, 50, 9, 1, 1 }));
    T_ASSERT(!w3_terrain_rebuild_pending && map.vertices == drawn);
    T_FEQ(R_W3TerrainHeightAtPoint(50 * TILE_SIZE, 9 * TILE_SIZE), 0.0f, 0.001f);

    test_free(w3e);
    R_W3ClearTerrainDeformations();
    R_FreeCameraHeightMap(&w3_camera_height);
    test_free(map.vertices);
    tr.world = saved_world;
}
