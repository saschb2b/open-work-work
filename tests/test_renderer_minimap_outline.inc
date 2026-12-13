/* Four screen rays for the 1920x1080 Borderlands probe with the bounds narrowed
 * to 5376 world units. The viewport covers three quarters of the screen height. */
static void outline_rays(line3_t rays[4], float distance, float far_z, bool turned) {
    float const elevation = 56 * M_PI / 180;
    float const s = sinf(elevation), c = cosf(elevation);
    float const t = tanf(34.3f * M_PI / 360);
    vec3_t eye = { 0, -distance * c, 74 + distance * s };
    FOR_LOOP(i, 4) {
        float const v = (i < 2 ? t : -t);
        vec3_t dir = { (i % 2 ? 1 : -1) * t * 1920 / 810, c + s * v, -s + c * v };
        if (turned) {
            eye = (vec3_t){ -distance * c, 0, 74 + distance * s };
            dir = (vec3_t){ dir.y, -dir.x, dir.z };
        }
        rays[i].a = Vector3_mad(&eye, 2.0f * 100 * far_z / (100 + far_z), &dir);
        rays[i].b = Vector3_mad(&eye, far_z, &dir);
    }
    tr.viewDef.camerastate[0].eye = eye;
}

TEST(renderer_minimap, outline_tracks_target_distance_and_rotation) {
    struct render_globals saved = tr;
    war3map_t map = { .width = 97, .height = 97, .center = { -6144, -6144 } };
    tr.world = &map;
    tr.viewDef.minimapWorld = MAKE(rect_t, -2688, -2688, 5376, 5376);
    tr.viewDef.target = (vec3_t){ 0, 0, 74 };
    rect_t const screen = { 256.5f, 818.5f, 251, 249 };
    tr.minimapRect = screen;
    line3_t rays[4];
    rect_t box;
    float const distances[] = { 1650, 825, 2475, 1650 };
    float const widths[] = { 129, 58, 200, 55 };
    float const heights[] = { 55, 25, 84, 128 };
    FOR_LOOP(i, 4) {
        outline_rays(rays, distances[i], 5000, i == 3);
        T_ASSERT(R_MinimapCameraBounds(&screen, rays, &box));
        T_FEQ(box.x + box.w * 0.5f, 382, 0.5f);
        T_FEQ(box.y + box.h * 0.5f, 943, 0.5f);
        T_FEQ(box.w, widths[i], 1.1f);
        T_FEQ(box.h, heights[i], 1.1f);
    }
    /* Far clip cuts both upper corners, then all four corners. */
    outline_rays(rays, 1650, 2000, false);
    T_ASSERT(R_MinimapCameraBounds(&screen, rays, &box));
    T_FEQ(box.w, 136, 1.1f);
    T_FEQ(box.h, 92, 1.1f);
    outline_rays(rays, 1650, 500, false);
    T_ASSERT(R_MinimapCameraBounds(&screen, rays, &box));
    T_FEQ(box.w, 34, 1.1f);
    T_FEQ(box.h, 12, 1.1f);
    tr = saved;
}
