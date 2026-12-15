/* The model and ring share the render copy. Placement and orders read the untouched samples. */
TEST(client_entities, footprint_centre_only_moves_the_render_copy) {
    int const count = view_state.num_entities;
    renderEntity_t const saved = view_state.entities[0];
    centity_t const old = cl.ents[7];
    float const frac = cl.viewDef.lerpfrac;
    uint32_t const unit = EF_UNIT | EF_GROUND_CONFORM;
    struct { float collision; uint32_t flags; float shift, altitude; } const cases[] = {
        { 15, unit, 0 },
        { 16, unit, -16 },
        { 31, unit, -16 },
        { 32, unit, 0 },
        { 48, unit, -16 },
        { 48, unit | EF_BUILDING, 0 },
        { 31, EF_GROUND_CONFORM, 0 },
        { 31, EF_UNIT, 0 },
        { 31, unit | EF_SELECTION_CIRCLE_ON_WATER, 0 },
        { 31, unit, 0, 100 },
    };
    cl.viewDef.lerpfrac = 0.5f;
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        centity_t cent = { .prev.origin = { 251, -5, 40 },
            .current = { .number = 7, .origin = { 271, 15, 44 }, .flags = cases[i].flags,
                         .collision = cases[i].collision, .radius = 32, .ground_offset = cases[i].altitude } };
        view_state.num_entities = 0;
        V_AddClientEntity(&cent, false);
        renderEntity_t const *draw = &view_state.entities[0];
        T_FEQ(draw->origin.x, 261 + cases[i].shift, 0);
        T_FEQ(draw->origin.y, 5 + cases[i].shift, 0);
        T_FEQ(draw->origin.z, 42, 0);
        T_FEQ(draw->radius, 32, 0);
        T_FEQ(cent.current.origin.x, 271, 0);
        T_FEQ(cent.current.origin.y, 15, 0);
        cl.ents[7] = cent;
        CL_UpdateMovingEntity(&(viewMovingEntity_t){ .entity_index = 7 }, 0.75f);
        T_FEQ(draw->origin.x, 266 + cases[i].shift, 0);
        T_FEQ(draw->origin.y, 10 + cases[i].shift, 0);
        T_FEQ(draw->ground_origin.x, 266, 0);
        T_FEQ(draw->ground_origin.y, 10, 0);
    }
    cl.ents[7] = old;
    cl.viewDef.lerpfrac = frac;
    view_state.entities[0] = saved;
    view_state.num_entities = count;
}
