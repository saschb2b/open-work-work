/* #2108: under a script dialog or the game menu 1.29.2 holds the world and keeps the portrait, the autocast border and
 * the minimap's signals moving (tools/parity/probes/input-pause-hud.j). The HUD's models play on the HUD's clock
 * (viewDef_t.hud_ahead), a world model on the scene's. They all froze with the scene. */
TEST(mdx_ui, hud_models_play_on_while_the_scene_stands_still) {
    mdxSequence_t sequences[] = {
        { .name = "Stand", .interval = { 1000, 2000 } },
        { .name = "Portrait", .interval = { 3000, 4000 } },
    };
    mdxParticleEmitter_t emitter = { 0 };
    mdxCamera_t camera = { 0 };
    mdxModel_t mdx = { .sequences = sequences, .num_sequences = 2, .cameras = &camera, .emitters = &emitter };
    model_t model = { .mdx = &mdx };
    renderEntity_t entity = { .flags = RF_PORTRAIT_LIGHTING };
    drawSprite_t const sprite = { .model = &model, .anim = "#0", .start_time = 500, .id = &model };
    viewDef_t const saved = tr.viewDef;
    ri.MemAlloc = calloc_test; ri.MemFree = free;

    tr.viewDef.time = 600; tr.viewDef.deltaTime = 16;
    tr.viewDef.hud_ahead = tr.viewDef.hud_step = 0;
    MDLX_SetEntityAnimationFrame(&model, "Portrait", &entity);
    T_EQ(entity.frame, 3600);
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn_frame, 1100);
    mdx.sprites->emitters->accumulator = 0.75f;

    /* The pause: the scene's time stands at 600, the HUD has run on for 40 ms, the last 20 of them this frame. */
    tr.viewDef.deltaTime = 0;
    tr.viewDef.hud_ahead = tr.viewDef.hud_step = 20;
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    tr.viewDef.hud_ahead = 40;
    MDLX_SetEntityAnimationFrame(&model, "Portrait", &entity);
    T_EQ(entity.frame, 3640);
    MDLX_DrawSpriteInstance(&sprite, COLOR32_WHITE);
    T_EQ(drawn_frame, 1140);
    T_EQ(drawn.time, 640); T_EQ(drawn.deltaTime, 20);
    T_EQ(tr.viewDef.time, 600); T_EQ(tr.viewDef.deltaTime, 0);
    T_FEQ(mdx.sprites->emitters->accumulator, 0.75f, 0.0001f); /* drawn every frame: its particles are kept */
    entity.flags = 0;
    MDLX_SetEntityAnimationFrame(&model, "Stand", &entity);
    T_EQ(entity.frame, 1600);

    MDLX_ReleaseSprites(&mdx);
    tr.viewDef = saved;
}
