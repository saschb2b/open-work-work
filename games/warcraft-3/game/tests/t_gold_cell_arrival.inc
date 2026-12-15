/* #2024. The last visible point stays short of the cell centre. A worker
 * approaching from the north-west can use the corner shared by both faces. */
TEST(wc3_gold_mine_sides, enters_within_one_point_walk_of_the_approach_cell) {
    slkTestData_t *rows = parse_slk_string(gms_slk), *old = G_SetSLKRows("AbilityData", rows);
    vec2_t end;
    T_ASSERT(gms_approach(16, 400, &end));
    T_FEQ(end.x, 16, 0.1f);
    T_ASSERT(end.y > 186 && end.y <= 192);
    T_ASSERT(gms_approach(-239, 277, &end));
    T_EQ(level.time, 1800u);
    T_ASSERT(end.x < -144 && end.x >= -160);
    T_ASSERT(end.y > 176 && end.y <= 192);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A Peasant crossing the next diagonal square turns the opening walk east.
 * The worker can share the mine once it reaches the approach. */
TEST(wc3_gold_mine_sides, occupied_diagonal_leaves_by_the_free_side) {
    slkTestData_t *rows = parse_slk_string(gms_slk), *old = G_SetSLKRows("AbilityData", rows);
    vec2_t end;
    gms_neighbor = GMS_CROSSING;
    T_ASSERT(gms_approach(-239, 277, &end));
    gms_neighbor = GMS_CLEAR;
    T_EQ(level.time, 2100u);
    T_ASSERT(end.x > -128 && end.x < -112);
    T_ASSERT(end.y > 176 && end.y <= 192);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Five miners share the same approach. Treating every busy square as
 * crossing traffic cost the Human mine two deliveries in econ-harvest.j. */
TEST(wc3_gold_mine_sides, miners_share_the_diagonal) {
    slkTestData_t *rows = parse_slk_string(gms_slk), *old = G_SetSLKRows("AbilityData", rows);
    vec2_t end;
    gms_neighbor = GMS_MINER;
    T_ASSERT(gms_approach(-239, 277, &end));
    gms_neighbor = GMS_CLEAR;
    T_EQ(level.time, 1800u);
    T_ASSERT(end.x < -144 && end.x >= -160);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
