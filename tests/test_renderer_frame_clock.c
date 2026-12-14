/* RF_FRAME_CLOCK (R_AdvanceFrameClocks, games/warcraft-3/renderer/mdx/r_mdx_clock.c): the frame of an entity the game
 * marks as running on its animation clock advances at render rate between two server samples, forward through the
 * loop of its sequence. Tree Tag 6.94's YOlb Lightning Bolt has a 300 ms Stand (333..633) whose layers are transparent
 * at both ends; the server samples it every 100 ms at 333, 433, 533 and 333 again (issue #1317). Linked into
 * test_renderer_model. */
#include "test.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"
#include "renderer/r_game.h"

static mdxSequence_t tfc_sequences[2] = {
    { .name = "Stand", .interval = { 333, 633 }, .flags = 1 },
    { .name = "Stand Alternate", .interval = { 833, 1133 }, .flags = 1 },
};
static mdxModel_t tfc_mdx = { .sequences = tfc_sequences, .num_sequences = 2 };
static model_t tfc_model = { .modeltype = ID_MDLX, .mdx = &tfc_mdx };

/* The entity one render frame draws at `frac` of the tick from the older server sample to the newer one. */
static renderEntity_t tfc_draw(uint32_t oldframe, uint32_t frame, float frac, uint32_t flags) {
    renderEntity_t ent = { .model = &tfc_model, .frame = frame, .oldframe = oldframe, .flags = flags };
    viewDef_t view = { .entities = &ent, .num_entities = 1, .lerpfrac = frac };
    R_AdvanceFrameClocks(&view);
    return ent;
}

TEST(frame_clock, a_looping_stand_plays_forward_through_its_loop_at_render_rate) {
    uint32_t const samples[4] = { 333, 433, 533, 333 };
    uint32_t last = 333;
    FOR_LOOP(tick, 3) FOR_LOOP(step, 9) {
        renderEntity_t const ent = tfc_draw(samples[tick], samples[tick + 1], (float)(step + 1) / 10.0f, RF_FRAME_CLOCK);
        T_EQ(ent.oldframe, ent.frame); /* one frame for every track: alpha used to read the newer sample alone */
        T_ASSERT(ent.frame > last);    /* never backwards, also across the loop from 533 to 333 */
        T_ASSERT(ent.frame < 633);     /* and never on the transparent ends between two samples */
        last = ent.frame;
    }
    T_EQ(tfc_draw(533, 333, 0.5f, RF_FRAME_CLOCK).frame, 583);
}

TEST(frame_clock, samples_in_two_sequences_are_a_change_drawn_as_before) {
    renderEntity_t const ent = tfc_draw(500, 833, 0.5f, RF_FRAME_CLOCK);
    T_EQ(ent.oldframe, 500);
    T_EQ(ent.frame, 833);
}

TEST(frame_clock, an_entity_off_the_clock_keeps_its_two_samples) {
    renderEntity_t const ent = tfc_draw(533, 333, 0.5f, 0);
    T_EQ(ent.oldframe, 533);
    T_EQ(ent.frame, 333);
    T_ASSERT(MDLX_FrameHeld(&(renderEntity_t){ .frame = 632, .oldframe = 632 }));
}

TEST(frame_clock, a_collapsed_clock_frame_is_not_a_held_animation) {
    renderEntity_t const ent = tfc_draw(433, 533, 0.5f, RF_FRAME_CLOCK);
    T_EQ(ent.frame, 483);
    T_ASSERT(!MDLX_FrameHeld(&ent)); /* particles and ribbons keep emitting */
    T_EQ(tfc_draw(483, 483, 0.5f, RF_FRAME_CLOCK).frame, 483); /* a second render of a paused view stays put */
}

TEST(frame_clock, an_entity_without_an_mdx_model_is_left_alone) {
    renderEntity_t ent = { .frame = 333, .oldframe = 533, .flags = RF_FRAME_CLOCK };
    viewDef_t view = { .entities = &ent, .num_entities = 1, .lerpfrac = 0.5f };
    R_AdvanceFrameClocks(&view);
    T_EQ(ent.frame, 333);
    T_EQ(ent.oldframe, 533);
}
