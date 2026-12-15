/* wisp-tree-gap.j, shifted by the tree's position. Crossing the standing
 * row takes one more free column than two collision circles would allow. */
static float tag_cross(float span, bool harvest) {
    edict_t *tree, *walker = tad_scene(&tree, false);
    walker->s.origin2 = MAKE(vec2_t, 0, 672);
    gi.LinkEntity(walker);
    tad_unit(-span, 480);
    tad_unit(span, 480);
    if (harvest)
        harvest_start(walker, tree);
    else
        order_move(walker, Waypoint_add(&tree->s.origin2));
    FOR_LOOP(t, 40) {
        level.started = level.scriptsStarted = true;
        level.time += FRAMETIME;
        globals.RunFrame();
        if (walker->s.origin2.y <= 480)
            return fabsf(walker->s.origin2.x);
    }
    return NAN;
}

TEST(wc3_tree_approach_detour, harvest_needs_two_free_columns) {
    T_ASSERT(tag_cross(48, true) >= 96);
    T_ASSERT(tag_cross(64, true) < 32);
}

TEST(wc3_tree_approach_detour, move_needs_two_free_columns) {
    T_ASSERT(tag_cross(48, false) >= 96);
    T_ASSERT(tag_cross(64, false) < 32);
}
