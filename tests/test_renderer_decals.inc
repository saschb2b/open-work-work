/* test_renderer_decals.inc — the program that draws a ground picture (renderDecal_t), on the terrain and on a bridge.
 * What the recolouring one makes of it on a real driver: test_decal_pixels.inc. Included from test_renderer_game.c. */

static splat_shader_t const *decal_program(renderDecal_t decal) {
    viewDef_t const saved = tr.viewDef;
    texture_t texture = { .texid = 77 };
    decal.texture = &texture, decal.radius = 160;
    tr.viewDef = (viewDef_t){ .decals = &decal, .num_decals = 1, .rdflags = RDF_NOFRUSTUMCULL };
    test_splat_shader = NULL;
    R_DrawDecals();
    R_DrawEntityOverlays();
    tr.viewDef = saved;
    return test_splat_shader;
}

TEST(renderer_decals, another_colour_has_its_own_program_on_the_ground_and_on_a_bridge) {
    FOR_LOOP(bridge, 2) {
        splat_shader_t const *own = decal_program((renderDecal_t){ .supported = bridge });
        splat_shader_t const *other = decal_program((renderDecal_t){ .supported = bridge, .recolor = true });
        T_ASSERT(own == R_SPLAT_SHADER(&tr.shader_splat));
        T_ASSERT(other == R_SPLAT_SHADER(&recolor_shader));
    }
    R_ShutdownMarks();
}

TEST(renderer_decals, the_program_waits_for_the_first_other_colour_and_takes_the_own_rings_fog) {
    spriteState_t const saved = tr.shader_splat.state;
    R_ShutdownMarks();
    decal_program((renderDecal_t){ 0 });
    T_EQ(recolor_shader.prog.progid, 0);
    tr.shader_splat.state.fogEnable = true, tr.shader_splat.state.fogColor = (vec3_t){ 1, 0.5f, 0.25f };
    tr.shader_splat.state.fogParams = (vec4_t){ 1, 2, 3, 1 }, tr.shader_splat.state.scene.mode = LIGHTING_ENHANCED;
    decal_program((renderDecal_t){ .recolor = true });
    T_NE(recolor_shader.prog.progid, 0);
    T_ASSERT(recolor_shader.state.fogEnable);
    T_FEQ(recolor_shader.state.fogColor.y, 0.5f, 0); T_FEQ(recolor_shader.state.fogParams.z, 3, 0);
    T_EQ(recolor_shader.state.scene.mode, LIGHTING_ENHANCED);
    tr.shader_splat.state = saved;
    R_ShutdownMarks();
    T_EQ(recolor_shader.prog.progid, 0);
}
