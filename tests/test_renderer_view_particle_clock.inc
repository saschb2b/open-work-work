/* Included from test_renderer_view.c, which builds the production r_view.c with stubbed passes. */

/* The HUD portrait (SCR_LayoutDrawPortrait) and the menu's model views zero their viewDef, so their deltaTime was 0:
 * the PRE2 emitters of an isolated scene never emitted or aged, and the Wisp portrait lost the cyan dust that covers
 * its face in 1.29.2 (#2034). A view without a step gets the time since its particle scene last drew. */
TEST(renderer_view, an_isolated_view_without_a_step_ages_its_particles_by_the_time_since_it_last_drew) {
    renderEntity_t entity = { .instance_id = 505, .model = (model_t const *)(uintptr_t)1 };
    viewDef_t view = { .time = 1000, .rdflags = RDF_NOWORLDMODEL | RDF_USE_ENTITY_CAMERA | RDF_ISOLATED_PARTICLES,
        .entities = &entity, .num_entities = 1 };
    void *(*saved_alloc)(long) = ri.MemAlloc;
    void (*saved_free)(handle_t) = ri.MemFree;

    camera = true;
    ri.MemAlloc = test_particle_scene_alloc;
    ri.MemFree = test_particle_scene_free;
    R_RenderFrame(&view);
    T_EQ(drawn.deltaTime, 0u); /* a new scene has nothing to catch up on */
    view.time = 1040;
    R_RenderFrame(&view);
    T_EQ(drawn.deltaTime, 40u);
    view.time = 1100, view.deltaTime = 16;
    R_RenderFrame(&view);
    T_EQ(drawn.deltaTime, 16u); /* a caller's own step wins */
    view.time = 1150, view.deltaTime = 0;
    R_RenderFrame(&view);
    T_EQ(drawn.deltaTime, 50u);
    view.rdflags &= ~RDF_ISOLATED_PARTICLES; /* a transient scene keeps no clock */
    R_RenderFrame(&view);
    T_EQ(drawn.deltaTime, 0u);
    R_ReleaseEntityCameraEvents(entity.instance_id);
    R_ClearEntityCameraParticleScenes();
    ri.MemAlloc = saved_alloc;
    ri.MemFree = saved_free;
}
