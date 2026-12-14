/* #1265: 1.29.2 edges the minimap's area while its short/long side ratio is below 121/128. A live SetCameraBounds
 * sweep (tools/parity/probes/minimap-edge-cutoff.j, a 9216-wide area) drew the lines at 0.9452 and none at 0.9454, at
 * 800x600 and at 1920x1080. Only wide areas were swept; a tall one takes the same ratio here (#1205's tall maps). */
TEST(renderer_game, minimap_edges_below_121_of_128) {
    struct render_globals saved = tr;
    stbIniCache_t none = {0};
    R_W3SetMinimapColors(&none);
    rect_t const frame = { 9, 455, 140, 138 };
    T_EQ(rmb_draw(&frame, 9216, 9216 * 0.944f), 2u);
    T_EQ(rmb_draw(&frame, 9216, 9216 * 0.9452f), 2u);
    T_EQ(rmb_draw(&frame, 9216, 9216 * 0.9454f), 0u);
    T_EQ(rmb_draw(&frame, 9216 * 0.9452f, 9216), 2u);
    T_EQ(rmb_draw(&frame, 9216 * 0.9454f, 9216), 0u);
    tr = saved;
}
