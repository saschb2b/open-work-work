/* test_renderer_shadow_fade.inc — an entity the game marks fade_shadow (EF_FADE_SHADOW) darkens the ground with its
 * tint's alpha too (#2278): 1.29.2 fades an invisible unit's shadow for its owner, but not a unit whose
 * SetUnitVertexColor alpha is low (tools/parity/probes/shadow-fade.j). Included from test_renderer_game.c. */

TEST(renderer_game, a_fade_shadow_entity_weighs_its_shadow_by_the_tint_alpha) {
    struct render_globals saved = tr;
    war3map_t map = {0};
    texture_t texture = { .width = 9, .height = 5 };
    renderEntity_t entity = { .shadow = &texture, .origin = {1000, 2000, 0}, .tint = {255, 255, 255, 148},
                              .tint_valid = true };
    vec2_t origin = {1000, 2000};
    tr.world = &map; tr.viewDef.rdflags = RDF_NOFRUSTUMCULL;
    R_DrawEntityShadow(&entity, &origin, true);
    T_EQ(test_splat_color.a, 128); /* an authored tint alone leaves the shadow whole */
    entity.fade_shadow = true;
    R_DrawEntityShadow(&entity, &origin, true);
    T_EQ(test_splat_color.a, 74); /* round(128 * 148 / 255) */
    T_EQ(test_splat_color.r, 0); T_EQ(test_splat_color.g, 0); T_EQ(test_splat_color.b, 0);
    tr = saved;
}
