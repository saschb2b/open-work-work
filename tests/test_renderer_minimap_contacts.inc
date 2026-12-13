static vec2_t contact_world;
static bool contact_on_map; /* test_renderer_minimap_camp_size.inc: the contact lands at its world point */

bool R_WorldToMinimap(vec2_t const *world, vec2_t *out) {
    contact_world = *world;
    if (contact_on_map) *out = *world;
    return contact_on_map;
}

/* Seven stationary Shades in #1187, then offsets of +48 and +96 on each axis. */
TEST(renderer_game, minimap_units_move_only_at_tile_edges) {
    renderEntity_t e = { .number = 1, .effect_flags = wc3_minimap_contact_set(0, WC3_MINIMAP_CONTACT_UNIT) };
    for (int i = -3; i <= 3; i++) {
        for (int offset = 0; offset <= 96; offset += 48) {
            e.origin.x = i * 128 + offset;
            e.origin.y = i * 64 + offset;
            R_DrawMinimapEntityMarker(&e);
            T_FEQ(contact_world.x, i * 128, 0.001f);
            int const y = i * 64 + (i % 2 ? (offset == 96 ? 64 : -64) : 0);
            T_FEQ(contact_world.y, y, 0.001f);
        }
    }
    e.flags = RF_BUILDING;
    R_DrawMinimapEntityMarker(&e);
    T_FEQ(contact_world.x, e.origin.x, 0.001f);
    T_FEQ(contact_world.y, e.origin.y, 0.001f);
}
