/* The colours a health bar is drawn in (cl_health_bar.h). Over a unit the renderer may name its side's colour (#2967);
 * the life that is lost then shows a quarter of it. */
static struct { uint32_t draws; rect_t rect[4]; color32_t color[4]; } hbc_seen;
static bool hbc_by_side;

static void hbc_image(texture_t const *texture, rect_t const *screen, rect_t const *uv, color32_t color) {
    (void)texture, (void)uv;
    if (hbc_seen.draws < 4) hbc_seen.rect[hbc_seen.draws] = *screen, hbc_seen.color[hbc_seen.draws] = color;
    hbc_seen.draws++;
}

static bool hbc_side(entityState_t const *unit, uint32_t viewer, color32_t *color) {
    *color = MAKE(color32_t, 200, 100 + (uint8_t)viewer, (uint8_t)unit->player, 255);
    return hbc_by_side;
}

static bool hbc_is(uint32_t draw, uint8_t r, uint8_t g, uint8_t b) {
    color32_t const c = hbc_seen.color[draw];
    return c.r == r && c.g == g && c.b == b && c.a == 255;
}

/* One bar at half life: over unit 7 of player 8, or one of the HUD. */
static void hbc_draw(bool over_unit) {
    uiFrame_t const frame = { .stat = over_unit ? UI_STAT_CONTEXT_HEALTH : 0, .flagsvalue = UIFLAG_HEALTH_GRADIENT,
        .tex = { .index = 1 }, .value = 0.5f };
    rect_t const screen = { 0.1f, 0.2f, 0.4f, 0.05f };
    memset(&hbc_seen, 0, sizeof(hbc_seen));
    SCR_LayoutDrawStatusbar(&frame, &screen);
}

TEST(client_layout, health_fraction_gradient_follows_portrait_colour) {
    color32_t color;
    color = SCR_HealthFractionColor(0.0f);
    T_EQ(color.r, 255); T_EQ(color.g, 0); T_EQ(color.b, 0);
    color = SCR_HealthFractionColor(0.25f);
    T_EQ(color.r, 255); T_EQ(color.g, 128); T_EQ(color.b, 0);
    color = SCR_HealthFractionColor(0.5f);
    T_EQ(color.r, 255); T_EQ(color.g, 255); T_EQ(color.b, 0);
    color = SCR_HealthFractionColor(0.75f);
    T_EQ(color.r, 128); T_EQ(color.g, 255); T_EQ(color.b, 0);
    color = SCR_HealthFractionColor(1.0f);
    T_EQ(color.r, 0); T_EQ(color.g, 255); T_EQ(color.b, 0);
    color = SCR_HealthFractionColor(-1.0f);
    T_EQ(color.r, 255); T_EQ(color.g, 0);
    color = SCR_HealthFractionColor(2.0f);
    T_EQ(color.r, 0); T_EQ(color.g, 255);
}

TEST(client_layout, a_bar_over_a_unit_takes_its_sides_colour) {
    refExport_t const saved = re;
    entityState_t const unit = cl.ents[7].current;
    uint32_t const hover = cl.hover_entity, viewer = cl.playerstate.number;
    texture_t const *const pic = cl.pics[1];
    SCR_ClearLayer(NULL, LAYER_WORLD_HOVER);
    cl.hover_entity = 7, cl.playerstate.number = 20, cl.pics[1] = (texture_t *)(uintptr_t)1;
    cl.ents[7].current = MAKE(entityState_t, .model = 1, .player = 8, .flags = EF_HOVER_HEALTH, .stats = { [ENT_HEALTH] = 128 });
    re.DrawImage = hbc_image, re.HealthBarColor = hbc_side;

    /* The default: the life's colour and nothing behind it, as before. */
    hbc_by_side = false, hbc_draw(true);
    T_EQ(hbc_seen.draws, 1);
    T_ASSERT(hbc_is(0, 254, 255, 0));
    /* By side: the whole bar in a quarter of the colour, then the life that is left in the colour itself. */
    hbc_by_side = true, hbc_draw(true);
    T_EQ(hbc_seen.draws, 2);
    T_ASSERT(hbc_is(0, 50, 30, 2) && hbc_is(1, 200, 120, 8));
    T_FEQ(hbc_seen.rect[0].w, 0.4f, 0.0001f);
    T_FEQ(hbc_seen.rect[1].w, 0.4f * 128 / 255, 0.0001f);
    /* A bar of the HUD keeps the life's colour. */
    hbc_draw(false);
    T_EQ(hbc_seen.draws, 1);
    T_ASSERT(hbc_is(0, 255, 255, 0));

    re = saved, cl.ents[7].current = unit, cl.hover_entity = hover, cl.playerstate.number = viewer, cl.pics[1] = pic;
}
