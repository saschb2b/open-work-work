/* A two-column cursor straddles the east edge of a rectangular footprint. The occupied
 * column misses the object's smaller collision circle. Touching the east edge is legal. */
void CM_SetupTestWorldBounds(box2_t const *bounds);

TEST(client_cursor, footprint_marks_only_overlapping_cells) {
    entityState_t cursor = { .pathing_width = 2, .pathing_height = 2,
        .pathing_preview = EntityPathingPreviewPack(0, CM_PATHING_UNWALKABLE, 0) };
    entityState_t *old_cursor = cl.cursorEntity, old = cl.ents[1].current;
    uint32_t count = cl.num_active, first = cl.active_entities[0];
    int saved = view_state.num_splat_rects;
    CM_SetupTestWorldBounds(&(box2_t){ .min = {-256, -256}, .max = {256, 256} });
    CM_SetupPathMap(16, 16, NULL);
    cl.cursorEntity = &cursor;
    cl.num_active = 1;
    cl.active_entities[0] = 1;
    cl.ents[1].current = (entityState_t){ .number = 1, .pathing_width = 8, .pathing_height = 4, .collision = 48 };
    FOR_LOOP(i, 3) {
        view_state.num_splat_rects = 0;
        if (i == 1) cursor.pathing_preview = EntityPathingPreviewPack(1, CM_PATHING_UNWALKABLE, 0);
        if (i == 2) {
            cursor.pathing_preview = EntityPathingPreviewPack(0, CM_PATHING_UNWALKABLE, 0);
            cl.ents[1].current.flags |= EF_NOT_SELECTABLE;
        }
        CL_AddBuildingPlacementGrid(&(vec3_t){128, 32, 0});
        T_EQ(view_state.num_splat_rects, 4);
        FOR_LOOP(j, 4) {
            color32_t c = view_state.splat_rects[j].color;
            bool blocked = !i && j < 2;
            T_EQ(c.r, blocked ? 255 : 0);
            T_EQ(c.g, blocked ? 0 : 255);
        }
    }
    cl.ents[1].current = old;
    cl.active_entities[0] = first;
    cl.num_active = count;
    cl.cursorEntity = old_cursor;
    view_state.num_splat_rects = saved;
    CM_SetupPathMap(0, 0, NULL);
    CM_SetupTestWorldBounds(NULL);
}
