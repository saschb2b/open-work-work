/* test_renderer_minimap_ping.inc — a minimap ping fades out with its model's Death once its duration is over (#749).
 * Included by test_renderer_game.c, whose translation unit holds the game renderer (R_DrawMinimapPing).
 *
 * Measured 2026-12-13 in 1.29.2 (tools/oww.py retail --video, the minimap at 60 frames a second, probe pg3,
 * docs/games/warcraft-3/alerts-and-minimap-pings.md#the-pings-model): a 2 s PingMinimap and PingMinimapEx(..., false)
 * loop their ring for 2.0 s and then fade it out over about 0.2 s, 2.23 s in all; PingMinimapEx(..., true) fades
 * its "!" the same way. That is Minimap-Ping.mdl's Death (2500-2833) and AllyPing Death (5000-5333). Ours dropped the
 * ping at its duration. */

static mdxSequence_t const rmp_sequences[] = {
    { .name = "Birth", .interval = { 0, 1333 } },
    { .name = "Stand", .interval = { 1500, 2333 } },
    { .name = "Death", .interval = { 2500, 2833 } },
    { .name = "AllyPing Birth", .interval = { 3000, 3833 } },
    { .name = "AllyPing Stand", .interval = { 4000, 4833 } },
    { .name = "AllyPing Death", .interval = { 5000, 5333 } },
};

/* Draws a ping that began at 1000 and whose duration ends at 3000, at `now`; answers whether it still drew. */
static bool rmp_draw(model_t const *model, uint32_t flags, uint32_t now) {
    uint32_t const old_time = tr.viewDef.time;
    bool drawn;
    tr.viewDef.time = now;
    memset(&cursor_drawn, 0, sizeof(cursor_drawn));
    drawn = R_DrawMinimapPing(&MAKE(drawMinimapPing_t, .model = model, .flags = flags, .start_time = 1000, .end_time = 3000, .id = model));
    tr.viewDef.time = old_time;
    return drawn;
}

TEST(renderer_game, minimap_ping_fades_out_with_its_death_after_its_duration) {
    mdxModel_t mdx = { .sequences = (mdxSequence_t *)rmp_sequences, .num_sequences = 6 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };

    T_ASSERT(rmp_draw(&model, 0, 2999));
    T_STREQ(cursor_drawn.anim, "Stand");
    T_ASSERT(rmp_draw(&model, 0, 3000));
    T_STREQ(cursor_drawn.anim, "Death");
    T_EQ(cursor_drawn.start_time, 3000);
    T_ASSERT(rmp_draw(&model, MINIMAP_PING_ALERT, 3332));
    T_STREQ(cursor_drawn.anim, "Death");
    T_ASSERT(!rmp_draw(&model, 0, 3333)); /* the Death's 333 ms are over: nothing is left to draw */
    T_ASSERT(cursor_drawn.anim == NULL);
    T_ASSERT(rmp_draw(&model, MINIMAP_PING_EXTRA_EFFECTS, 3100));
    T_STREQ(cursor_drawn.anim, "AllyPing Death");
    T_ASSERT(!rmp_draw(&model, MINIMAP_PING_EXTRA_EFFECTS, 3333));
    /* A paused scene stands at 2000; the ping runs out on the HUD's clock all the same (#2108). */
    tr.viewDef.hud_ahead = 1000;
    T_ASSERT(rmp_draw(&model, 0, 2000));
    T_STREQ(cursor_drawn.anim, "Death");
    T_ASSERT(!rmp_draw(&model, 0, 2333));
    tr.viewDef.hud_ahead = 0;
    /* A skin's model without a Death ends at the ping's duration, as every ping did. */
    mdx.num_sequences = 2;
    T_ASSERT(rmp_draw(&model, 0, 2999));
    T_ASSERT(!rmp_draw(&model, 0, 3000));
}
