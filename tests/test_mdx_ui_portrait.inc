/* Portrait sequence selection matches retail 1.29.2: required animation tags (Upgrade First/Second/Third,
 * Alternate) win over untagged base Portrait sequences, Talk falls back to the same tags without Talk, and
 * embedded-camera models without any Portrait sequence fall back to Stand instead of sequences[0] (Birth/Walk). */
TEST(mdx_ui, portrait_selects_upgrade_and_alternate_tags) {
    mdxCamera_t camera = { 0 };
    mdxSequence_t tower_seqs[] = {
        { .name = "Birth", .interval = { 0, 1000 }, .flags = 1 },
        { .name = "Stand Ready Attack", .interval = { 1000, 2000 } },
        { .name = "Portrait -1", .interval = { 2000, 3000 } },
        { .name = "Portrait Upgrade First", .interval = { 3000, 4000 } },
        { .name = "Portrait Upgrade Second", .interval = { 4000, 5000 } },
        { .name = "Portrait Upgrade Third", .interval = { 5000, 6000 } },
    };
    mdxModel_t tower_mdx = { .sequences = tower_seqs, .num_sequences = 6, .cameras = &camera };
    model_t tower = { .mdx = &tower_mdx };
    renderEntity_t entity = { .flags = RF_PORTRAIT_LIGHTING };
    uint32_t const saved = tr.viewDef.time;

    tr.viewDef.time = 150;
    T_ASSERT(MDLX_SetEntityAnimationFrame(&tower, "Portrait", &entity));
    T_EQ(entity.frame, 2150);
    T_ASSERT(MDLX_SetEntityAnimationFrame(&tower, "Portrait upgrade first", &entity));
    T_EQ(entity.frame, 3150);
    T_ASSERT(MDLX_SetEntityAnimationFrame(&tower, "Portrait upgrade second", &entity));
    T_EQ(entity.frame, 4150);
    T_ASSERT(MDLX_SetEntityAnimationFrame(&tower, "Portrait upgrade third", &entity));
    T_EQ(entity.frame, 5150);
    /* A talking request on a building without a Talk track keeps its upgrade tier. */
    T_ASSERT(MDLX_SetEntityAnimationFrame(&tower, "Portrait Talk upgrade second", &entity));
    T_EQ(entity.frame, 4150);

    /* Druid of the Claw / Talon list Alternate AlternateEx sequences before the untagged Portrait - 1. */
    mdxSequence_t druid_seqs[] = {
        { .name = "Portrait Alternate AlternateEx - 1", .interval = { 1000, 2000 } },
        { .name = "Portrait Talk Alternate AlternateEx - 1", .interval = { 2000, 3000 } },
        { .name = "Portrait - 1", .interval = { 3000, 4000 } },
        { .name = "Portrait Talk - 1", .interval = { 4000, 5000 } },
    };
    mdxModel_t druid_mdx = { .sequences = druid_seqs, .num_sequences = 4, .cameras = &camera };
    model_t druid = { .mdx = &druid_mdx };
    T_ASSERT(MDLX_SetEntityAnimationFrame(&druid, "Portrait", &entity));
    T_EQ(entity.frame, 3150);
    T_ASSERT(MDLX_SetEntityAnimationFrame(&druid, "Portrait Talk", &entity));
    T_EQ(entity.frame, 4150);
    T_ASSERT(MDLX_SetEntityAnimationFrame(&druid, "Portrait alternate", &entity));
    T_EQ(entity.frame, 1150);
    T_ASSERT(MDLX_SetEntityAnimationFrame(&druid, "Portrait Talk alternate", &entity));
    T_EQ(entity.frame, 2150);

    /* Tree of Ages portrait lacks Upgrade First and falls back to lowercase "portrait". */
    mdxSequence_t tree_seqs[] = {
        { .name = "Stand", .interval = { 0, 1000 } },
        { .name = "portrait", .interval = { 1000, 2000 } },
        { .name = "Birth", .interval = { 2000, 3000 }, .flags = 1 },
    };
    mdxModel_t tree_mdx = { .sequences = tree_seqs, .num_sequences = 3, .cameras = &camera };
    model_t tree = { .mdx = &tree_mdx };
    T_ASSERT(MDLX_SetEntityAnimationFrame(&tree, "Portrait upgrade first", &entity));
    T_EQ(entity.frame, 1150);
    tr.viewDef.time = saved;
}

TEST(mdx_ui, portrait_falls_back_to_stand_over_birth_or_walk) {
    mdxCamera_t camera = { 0 };
    renderEntity_t entity = { .flags = RF_PORTRAIT_LIGHTING };
    uint32_t const saved = tr.viewDef.time;
    tr.viewDef.time = 150;

    /* CityBuildingLarge_0 / GrainWarehouse / ShimmeringPortal: CAMS present, Birth is sequence 0, no Portrait. */
    mdxSequence_t bldg_seqs[] = {
        { .name = "Birth", .interval = { 0, 60000 }, .flags = 1 },
        { .name = "Stand", .interval = { 61000, 62000 } },
        { .name = "Death", .interval = { 63000, 64000 }, .flags = 1 },
    };
    mdxModel_t bldg_mdx = { .sequences = bldg_seqs, .num_sequences = 3, .cameras = &camera };
    model_t bldg = { .mdx = &bldg_mdx };
    T_ASSERT(MDLX_SetEntityAnimationFrame(&bldg, "Portrait", &entity));
    T_EQ(entity.frame, 61150);
    T_ASSERT(MDLX_SetEntityAnimationFrame(&bldg, "Portrait Talk", &entity));
    T_EQ(entity.frame, 61150);

    /* Destroyer ship: Walk is sequence 0, Stand - 1 is sequence 1. */
    mdxSequence_t ship_seqs[] = {
        { .name = "Walk", .interval = { 0, 1000 } },
        { .name = "Stand - 1", .interval = { 1000, 2000 } },
    };
    mdxModel_t ship_mdx = { .sequences = ship_seqs, .num_sequences = 2, .cameras = &camera };
    model_t ship = { .mdx = &ship_mdx };
    T_ASSERT(MDLX_SetEntityAnimationFrame(&ship, "Portrait", &entity));
    T_EQ(entity.frame, 1150);

    /* Custom tiered building with CAMS and Stand Upgrade First, but no Portrait sequence. */
    mdxSequence_t custom_seqs[] = {
        { .name = "Birth", .interval = { 0, 1000 }, .flags = 1 },
        { .name = "Stand", .interval = { 1000, 2000 } },
        { .name = "Stand Upgrade First", .interval = { 2000, 3000 } },
    };
    mdxModel_t custom_mdx = { .sequences = custom_seqs, .num_sequences = 3, .cameras = &camera };
    model_t custom = { .mdx = &custom_mdx };
    T_ASSERT(MDLX_SetEntityAnimationFrame(&custom, "Portrait upgrade first", &entity));
    T_EQ(entity.frame, 2150);

    /* Spider Crab / Hermit Crab: Stand - Var1 after Walk. */
    mdxSequence_t crab_seqs[] = {
        { .name = "Walk", .interval = { 0, 1000 } },
        { .name = "Stand - Var1", .interval = { 1000, 2000 } },
    };
    mdxModel_t crab_mdx = { .sequences = crab_seqs, .num_sequences = 2, .cameras = &camera };
    model_t crab = { .mdx = &crab_mdx };
    T_ASSERT(MDLX_SetEntityAnimationFrame(&crab, "Portrait", &entity));
    T_EQ(entity.frame, 1150);
    tr.viewDef.time = saved;
}
