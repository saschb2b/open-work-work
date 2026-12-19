/* Where the hover label hangs (#3089). A unit's is 16 above its model's current sequence. 1.29.2 gives an item and a
 * breakable object one height each, whatever the model: a chest, a rune and a tome all have it at 100 above the ground,
 * crates, a barricade and a gate at 200. Only what the pointer can mark has a label; other callers get the model. */
TEST(renderer_game, hover_label_height_of_units_items_and_breakables) {
    mdxSequence_t sequences[] = {
        { .interval = { 0, 100 }, .bounds.box = { .max = { .z = 40 } } },
        { .interval = { 200, 300 }, .bounds.box = { .max = { .z = 260 } } },
    };
    mdxModel_t mdx = { .sequences = sequences, .num_sequences = 2, .info.bounds.box.max.z = 500 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t unit = { .model = &model, .origin = { 1, 2, 100 }, .scale = 2, .frame = 250,
        .flags = RF_UNIT, .pointed = true, .hover_bar = true };
    renderEntity_t item = { .model = &model, .origin = { 1, 2, 100 }, .scale = 2, .frame = 250, .pointed = true };
    renderEntity_t gate = item, scenery = item;
    vec3_t top;

    gate.hover_bar = true;
    scenery.pointed = false;
    T_ASSERT(R_EntityOverheadPosition(&unit, &top)); T_FEQ(top.z, 100 + 260 * 2 + 16, 0.01f);
    unit.hover_bar = false; /* an invulnerable building */
    T_ASSERT(R_EntityOverheadPosition(&unit, &top)); T_FEQ(top.z, 100 + 260 * 2 + 16, 0.01f);
    T_ASSERT(R_EntityOverheadPosition(&item, &top)); T_FEQ(top.z, 200, 0.01f);
    T_FEQ(top.x, 1, 0.01f); T_FEQ(top.y, 2, 0.01f);
    T_ASSERT(R_EntityOverheadPosition(&gate, &top)); T_FEQ(top.z, 300, 0.01f);
    T_ASSERT(R_EntityOverheadPosition(&scenery, &top)); T_FEQ(top.z, 100 + 260 * 2, 0.01f);
}
