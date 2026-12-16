/* A placed building uses its world idle, even when it also carries a camera and a portrait backdrop.
 * The vault uses lower case, the tavern a number and the tower only a tagged Stand after Birth. */
TEST(mdx_ui, world_stand_never_uses_the_portrait_camera_backdrop) {
    mdxSequence_t sequences[] = {
        { .name = "Birth", .interval = { 0, 1000 } },
        { .name = "Portrait -1", .interval = { 1000, 2000 } },
        { .name = "Stand Ready Attack", .interval = { 2000, 3000 } },
        { .name = "Stand 1", .interval = { 3000, 4000 } },
    };
    mdxCamera_t camera = { 0 };
    mdxModel_t mdx = { .sequences = sequences, .num_sequences = 4, .cameras = &camera };
    model_t model = { .mdx = &mdx };
    renderEntity_t entity = { 0 };
    uint32_t const saved = tr.viewDef.time;
    tr.viewDef.time = 150;
    T_ASSERT(MDLX_SetEntityAnimationFrame(&model, "stand", &entity));
    T_EQ(entity.frame, 3150);
    memcpy(sequences[3].name, "stand", sizeof("stand"));
    MDLX_SetEntityAnimationFrame(&model, "Stand", &entity);
    T_EQ(entity.frame, 3150);
    mdx.num_sequences = 3;
    MDLX_SetEntityAnimationFrame(&model, "Stand", &entity);
    T_EQ(entity.frame, 2150);
    entity.flags = RF_PORTRAIT_LIGHTING;
    MDLX_SetEntityAnimationFrame(&model, "Stand", &entity);
    T_EQ(entity.frame, 1150);
    tr.viewDef.time = saved;
}
