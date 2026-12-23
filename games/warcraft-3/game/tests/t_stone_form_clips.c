#ifdef BZ_TESTS

/* The clips and heights of Gargoyle Stone Form (#3222). 1.29.2, filmed with tools/parity/probes/input-stone-form.j: the
 * Gargoyle plays Morph from the order on, over its change into the statue. That clip has the flight in it, so the unit's
 * own height goes to 0 during the ability's DataC. Back, it plays Morph Alternate on the ground for its Dur and rises
 * during DataC. A script reads the height a form ends at from the order on. Ours changed the one form into the other
 * without a clip, at once. */

#include "t_utils.h"
#include "../skills/s_skills.h"

#define SFC_GARGOYLE MAKEFOURCC('u', 'g', 'a', 'r')
#define SFC_STATUE MAKEFOURCC('u', 'g', 'r', 'm')
#define SFC_START 1000u // milliseconds; level.time when every test orders
#define SFC_TURN_FRAME 7u // frames; the landing's DataD and Dur here, 0.7 s, inside the 1 s of the fixture's Morph
#define SFC_CLIP_FRAME 10u // frames; the end of either clip
#define SFC_LANDED_FRAME 5u // frames; the 0.5 s of DataC, from the landing's order on
#define SFC_RISE_FRAME 5u // frames; the takeoff's Dur, 0.5 s
#define SFC_RISEN_FRAME 10u // frames; the takeoff's Dur and DataC
#define SFC_HEIGHT 240.0f // world units; the Gargoyle's moveHeight
#define SFC_TABLES 5 // the SLK tables the form reads, each with its fixture text

/* Stone Form's row in 1.29.2, but for its Landing Delay Time (DataD), 0.5 there. */
static char const sfc_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cool1\"\nC;X5;K\"Dur1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\nC;X9;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K1\nC;X4;K30\nC;X5;K0.5\nC;X6;K\"ugar\"\nC;X7;K0.5\nC;X8;K0.2\n"
    "C;X9;K\"ugrm\"\nE\n";
/* Both forms have one model, as in the game. This one's Morph and Morph Alternate last 1 s each. */
static char const sfc_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"ugar\"\nC;Y2;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\n"
    "C;Y3;X1;K\"ugrm\"\nC;Y3;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nE\n";
/* A map's own model without either clip. */
static char const sfc_plain_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"ugar\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"ugrm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const sfc_unit_data[] =
    "ID;PWXL;N;EBB;Y3;X4\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"moveHeight\"\n"
    "C;Y2;X1;K\"ugar\"\nC;Y2;X2;K\"air\"\nC;Y2;X3;K\"fly\"\nC;Y2;X4;K240\n"
    "C;Y3;X1;K\"ugrm\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"\"\nC;Y3;X4;K0\nE\n";
static char const sfc_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"spd\"\n"
    "C;Y2;X1;K\"ugar\"\nC;Y2;X2;K410\nC;Y2;X3;K350\n"
    "C;Y3;X1;K\"ugrm\"\nC;Y3;X2;K410\nC;Y3;X3;K0\nE\n";
static char const sfc_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"ugar\"\nC;X2;K\"Astn\"\nC;X1;Y3;K\"ugrm\"\nC;X2;K\"Astn\"\nE\n";
static char const *const sfc_tables[SFC_TABLES] = { "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities" };

/* The rows in place of the shared fixture's, and the unit under test. */
typedef struct {
    slkTestData_t *rows[SFC_TABLES], *old[SFC_TABLES];
    edict_t *unit;
} sfcFix_t;

static void sfc_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* A unit of `type` as a script creates it, with the model `ui` names. */
static void sfc_begin(sfcFix_t *fix, uint32_t type, char const *ui) {
    char const *const texts[SFC_TABLES] = { sfc_abilities, ui, sfc_unit_data, sfc_unit_balance, sfc_unit_abilities };

    reset_entities(); setup_test_world(); level.time = SFC_START;
    FOR_LOOP(i, SFC_TABLES)
        fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(sfc_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig("[Astn]\nOrder=stoneform\nUnorder=unstoneform\n"));
    game.clients[0].ps.number = 0;
    fix->unit = unit_place(0, type, &MAKE(vec2_t, 0, 0), 0);
    T_FEQ(fix->unit->unitinfo.FlyHeight, type == SFC_GARGOYLE ? SFC_HEIGHT : 0.0f, 0.001f);
}

static void sfc_end(sfcFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, SFC_TABLES) G_SetSLKRows(sfc_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* The clip starts with the order and goes on over the change of type. The unit's own height is gone within DataC, while
 * the root of the game's clip climbs as far. */
TEST(wc3_stone_form_clips, a_landing_plays_morph_over_the_change_of_type) {
    sfcFix_t fix;
    sfc_begin(&fix, SFC_GARGOYLE, sfc_unit_ui);
    edict_t *const unit = fix.unit;

    T_ASSERT(unit_issueimmediateorder(unit, "stoneform"));
    animation_t const *const clip = unit->animation;
    T_ASSERT(clip && G_AnimationHasPrimary(clip, "morph") && !strstr(clip->name, "lternate"));
    T_FEQ(unit->unitinfo.FlyHeight, SFC_HEIGHT, 0.001f);
    T_FEQ(S_UnitFlyHeight(unit), 0, 0.001f);
    sfc_run(2);
    T_FEQ(unit->unitinfo.FlyHeight, SFC_HEIGHT * 0.6f, 0.01f);
    sfc_run(SFC_LANDED_FRAME - 2);
    T_FEQ(unit->unitinfo.FlyHeight, 0, 0.001f);
    sfc_run(SFC_TURN_FRAME - SFC_LANDED_FRAME - 1);
    T_EQ(unit->class_id, SFC_GARGOYLE);
    uint32_t const frame = unit->s.frame;
    T_ASSERT(frame > clip->interval[0]);

    sfc_run(1);
    T_EQ(unit->class_id, SFC_STATUE);
    T_ASSERT(unit->animation == clip);
    T_ASSERT(unit->s.frame >= frame);
    T_STREQ(unit->animation_props, "alternate"); /* for whatever comes next */
    T_FEQ(unit->unitinfo.FlyHeight, 0, 0.001f);
    sfc_run(SFC_CLIP_FRAME - SFC_TURN_FRAME - 1);
    T_ASSERT(unit->animation == clip);
    sfc_run(2);
    T_ASSERT(unit->animation && unit->animation != clip);
    T_STREQ(unit->animation_props, "alternate");
    sfc_end(&fix);
}

/* The type is back at once. The clip breaks the stone off while the Gargoyle is still on the ground. */
TEST(wc3_stone_form_clips, a_takeoff_plays_morph_alternate_and_then_rises) {
    sfcFix_t fix;
    sfc_begin(&fix, SFC_STATUE, sfc_unit_ui);
    edict_t *const unit = fix.unit;
    T_STREQ(unit->animation_props, "alternate");

    T_ASSERT(unit_issueimmediateorder(unit, "unstoneform"));
    T_EQ(unit->class_id, SFC_GARGOYLE);
    animation_t const *const clip = unit->animation;
    T_ASSERT(clip && G_AnimationHasPrimary(clip, "morph") && strstr(clip->name, "lternate"));
    T_STREQ(unit->animation_props, "");
    T_FEQ(S_UnitFlyHeight(unit), SFC_HEIGHT, 0.001f);
    sfc_run(SFC_RISE_FRAME);
    T_FEQ(unit->unitinfo.FlyHeight, 0, 0.001f);
    T_ASSERT(unit->animation == clip);
    sfc_run(2);
    T_ASSERT(unit->unitinfo.FlyHeight > 0.0f && unit->unitinfo.FlyHeight < SFC_HEIGHT);
    sfc_run(SFC_RISEN_FRAME - SFC_RISE_FRAME - 2);
    T_FEQ(unit->unitinfo.FlyHeight, SFC_HEIGHT, 0.001f);
    sfc_run(1);
    T_ASSERT(unit->animation != clip);
    sfc_end(&fix);
}

/* A move given to a Gargoyle that leaves the stone starts with the order's end, and the rise goes on under it. */
TEST(wc3_stone_form_clips, the_rise_goes_on_under_a_move) {
    vec2_t const at = { 600.0f, 0 };
    sfcFix_t fix;
    sfc_begin(&fix, SFC_STATUE, sfc_unit_ui);

    T_ASSERT(unit_issueimmediateorder(fix.unit, "unstoneform"));
    T_ASSERT(unit_issueorder(fix.unit, "move", &at));
    T_ASSERT(!G_UnitIsMoving(fix.unit));
    sfc_run(SFC_RISE_FRAME + 1);
    T_ASSERT(G_UnitIsMoving(fix.unit));
    T_ASSERT(!G_AnimationHasPrimary(fix.unit->animation, "morph"));
    T_ASSERT(fix.unit->unitinfo.FlyHeight < SFC_HEIGHT);
    sfc_run(SFC_RISEN_FRAME - SFC_RISE_FRAME - 1);
    T_FEQ(fix.unit->unitinfo.FlyHeight, SFC_HEIGHT, 0.001f);
    sfc_end(&fix);
}

/* A Gargoyle that turns to stone while it still rises goes on from the height it has. */
TEST(wc3_stone_form_clips, a_landing_during_the_rise_begins_where_the_unit_is) {
    sfcFix_t fix;
    sfc_begin(&fix, SFC_STATUE, sfc_unit_ui);
    edict_t *const unit = fix.unit;

    T_ASSERT(unit_issueimmediateorder(unit, "unstoneform"));
    sfc_run(SFC_RISE_FRAME + 2);
    float const height = unit->unitinfo.FlyHeight;
    T_ASSERT(height > 0.0f && height < SFC_HEIGHT);
    S_SpellEndCooldown(unit, MAKEFOURCC('A', 's', 't', 'n'));
    T_ASSERT(unit_issueimmediateorder(unit, "stoneform"));
    T_FEQ(unit->unitinfo.FlyHeight, height, 0.001f);
    sfc_run(1);
    T_FEQ(unit->unitinfo.FlyHeight, height * 0.8f, 0.01f);
    sfc_run(SFC_TURN_FRAME - 1);
    T_EQ(unit->class_id, SFC_STATUE);
    T_FEQ(unit->unitinfo.FlyHeight, 0, 0.001f);
    sfc_end(&fix);
}

/* A model without the clips still changes, stands and takes the new height. */
TEST(wc3_stone_form_clips, a_model_without_the_clips_stands) {
    sfcFix_t fix;
    sfc_begin(&fix, SFC_GARGOYLE, sfc_plain_ui);
    edict_t *const unit = fix.unit;

    T_ASSERT(unit_issueimmediateorder(unit, "stoneform"));
    T_ASSERT(unit->animation && G_AnimationHasPrimary(unit->animation, "stand"));
    sfc_run(SFC_TURN_FRAME);
    T_EQ(unit->class_id, SFC_STATUE);
    T_FEQ(unit->unitinfo.FlyHeight, 0, 0.001f);
    T_ASSERT(unit->animation && G_AnimationHasPrimary(unit->animation, "stand"));
    T_ASSERT(unit_issueimmediateorder(unit, "unstoneform"));
    T_EQ(unit->class_id, SFC_GARGOYLE);
    T_ASSERT(unit->animation && G_AnimationHasPrimary(unit->animation, "stand"));
    sfc_run(SFC_RISEN_FRAME);
    T_FEQ(unit->unitinfo.FlyHeight, SFC_HEIGHT, 0.001f);
    sfc_end(&fix);
}

#endif
