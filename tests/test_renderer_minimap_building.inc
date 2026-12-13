/* minimap-start.j (#1096). The Barracks in fog draws at 192/255 of the visible red. */
TEST(renderer_game, minimap_dim_building_in_fog) {
    struct render_globals saved = tr;
    color32_t const saved_red = minimap_enemy_color;
    war3map_t map = { .width = 3, .height = 3, .center = { -128, -128 } };
    uint8_t const grid[] = { 255, 255, 128, 255 };
    renderEntity_t barracks = { .owner = 7, .flags = RF_HOSTILE | RF_BUILDING, .origin = { -64, 64, 0 } };
    color32_t color;
    tr.world = &map;
    tr.viewDef.player = 0;
    tr.viewDef.game_variant = WC3_MINIMAP_ALLY_COLOR_MINIMAP;
    tr.viewDef.fow_width = tr.viewDef.fow_height = 2;
    tr.viewDef.fow_data = grid;
    tr.viewDef.rdflags = 0;
    minimap_enemy_color = MAKE(color32_t, 255, 0, 0, 255);
    R_MinimapOrdinaryContactTexture(&barracks, &color);
    T_EQ(color.r, 192);
    T_EQ(color.a, 255);
    tr.viewDef.rdflags = RDF_NOMINIMAPFOG;
    R_MinimapOrdinaryContactTexture(&barracks, &color);
    T_EQ(color.r, 255);
    tr.viewDef.rdflags = 0;
    barracks.origin.y = -64;
    R_MinimapOrdinaryContactTexture(&barracks, &color);
    T_EQ(color.r, 255);
    minimap_enemy_color = saved_red;
    tr = saved;
}
