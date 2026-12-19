#ifdef BZ_TESTS
/* t_tint_fades.c — the fades in the game datagram's tints (G_UnitTint, issue #1269): Banish and Spirit Walker's form
 * green at half alpha, Phase Shift at none, nothing for a unit without them, and scenery tinted only by its authored
 * colour, which the tint pass reads without asking doodads and destructables for statuses. The owner alone sees the
 * illusion's blue.
 * From a_state_draws_a_scripted_unit_at_its_own_alpha on: what 1.29.2 leaves of a script's colour (tint-order.j and
 * tint-morph.j, #2989). The engine multiplied the script's colour and every state's. */
#include "test.h"
#include "t_utils.h"

#define TF_OSPM MAKEFOURCC('o','s','p','m') // Spirit Walker's ethereal form, ethereal by unit type
#define TF_SCRIPT MAKE(color32_t, 200, 100, 50, 64) // a script's colour, a quarter opaque, as in both probes

/* The tint the datagram gives `number` for player 0, or false without one. */
static bool tf_tint(uint32_t number, color32_t *out) {
    uint8_t data[2048];
    edict_t *clent = &g_edicts[0];
    uint32_t size, offset;
    uint16_t header, count;
    clent->client = &game.clients[0], clent->client->ps.number = 0;
    size = G_WriteClientDatagram(clent, data, sizeof(data));
    if (size < sizeof(header)) return false;
    memcpy(&header, data, sizeof(header));
    offset = sizeof(header) + (header & BZ_GAME_DATAGRAM_COUNT_MASK) * sizeof(wc3WeatherEffect_t);
    if (header & BZ_GAME_DATAGRAM_LIGHTNING) {
        uint16_t lightning;
        memcpy(&lightning, data + offset, sizeof(lightning));
        offset += sizeof(lightning) + lightning * sizeof(lightningEffect_t);
    }
    if (!(header & BZ_GAME_DATAGRAM_ENTITY_TINTS)) return false;
    memcpy(&count, data + offset, sizeof(count));
    offset += sizeof(count);
    FOR_LOOP(i, count) {
        uint16_t entity;
        memcpy(&entity, data + offset, sizeof(entity));
        if (entity == number) return memcpy(out, data + offset + sizeof(entity), sizeof(*out)), true;
        offset += sizeof(entity) + sizeof(color32_t);
    }
    return false;
}

static edict_t *tf_unit(uint32_t class_id) {
    edict_t *unit;
    reset_entities(), setup_test_world(), level.time = 1000;
    unit = alloc_test_unit(class_id, 0, 0);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER;
    G_InitUnitState(unit);
    return unit;
}

TEST(wc3_tint_fades, banish_and_phase_shift_fade_and_a_plain_unit_has_none) {
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    color32_t color;
    T_ASSERT(!tf_tint(unit->s.number, &color));
    T_NOT_NULL(unit_applystatus(unit, &MAKE(status_application_t, .buff = "BHbn", .level = 1, .duration = 5.0f)));
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.r, 191); T_EQ(color.g, 255); T_EQ(color.b, 127); T_EQ(color.a, 128);
    T_NOT_NULL(unit_applystatus(unit, &MAKE(status_application_t, .buff = "Bpsh", .level = 1, .duration = 5.0f)));
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.a, 0);
}

TEST(wc3_tint_fades, spirit_walker_form_fades_without_a_status) {
    edict_t *unit = tf_unit(TF_OSPM);
    color32_t color;
    T_ASSERT(!unit_findstatus(unit, MAKEFOURCC('B','H','b','n')));
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.r, 191); T_EQ(color.g, 255); T_EQ(color.b, 127); T_EQ(color.a, 128);
}

/* A white model is 19, 95, 254 on screen as the player's own illusion in 1.29.2 (portrait-fade.j, #2943). */
TEST(wc3_tint_fades, the_owner_sees_an_illusion_in_retails_blue) {
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    color32_t color;
    unit->aiflags |= AI_ILLUSION;
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.r, 19); T_EQ(color.g, 95); T_EQ(color.b, 255); T_EQ(color.a, 255);
    unit->s.player = 1;
    T_ASSERT(!tf_tint(unit->s.number, &color));
}

/* A Banished unit with Permanent Invisibility stayed at half in 1.29.2; the two halves made a quarter here. */
TEST(wc3_tint_fades, an_invisible_unit_fades_no_further_when_banished) {
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    color32_t color;
    unit->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
    T_NOT_NULL(unit_applystatus(unit, &MAKE(status_application_t, .buff = "BHbn", .level = 1, .duration = 5.0f)));
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.r, 191); T_EQ(color.g, 255); T_EQ(color.b, 127); T_EQ(color.a, 128);
}

/* Over Permanent Invisibility's 2 s, 1.29.2's owner sees the unit fade evenly to half, then it is invisible. */
TEST(wc3_tint_fades, permanent_invisibility_fades_in_over_its_transition) {
    char const slk[] = "ID;PWXL;N;E;Y2;X4\nC;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Dur1\"\n"
                       "C;Y2;X1;K\"Apiv\"\nC;Y2;X2;K\"Apiv\"\nC;Y2;X3;K1\nC;Y2;X4;K2\nE\n";
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    color32_t color;
    unit->unit_state->overrides.added[0] = MAKEFOURCC('A','p','i','v');
    ARRAY_COUNT(unit->unit_state->overrides.added) = 1;
    S_PermanentInvisibilityInitialize(unit);
    T_ASSERT(!S_UnitHasInvisibilityState(unit));
    T_ASSERT(!tf_tint(unit->s.number, &color));
    level.time += 1000;
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.a, 191);
    T_ASSERT(!S_UnitHasInvisibilityState(unit));
    level.time += 1000;
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.a, 128);
    T_ASSERT(S_UnitHasInvisibilityState(unit));
    S_PermanentInvisibilityReveal(unit); /* an attack shows it at once, and it fades in again */
    T_ASSERT(!tf_tint(unit->s.number, &color));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_tint_fades, scenery_is_tinted_by_its_authored_colour_alone) {
    edict_t *tree = tf_unit(MAKEFOURCC('L','T','l','t'));
    color32_t color;
    tree->svflags = (tree->svflags & ~SVF_MONSTER) | SVF_STATIC_SCENERY, tree->s.player = PLAYER_NEUTRAL_PASSIVE;
    T_ASSERT(!tf_tint(tree->s.number, &color));
    tree->vertex_color = MAKE(color32_t, 10, 20, 30, 200);
    G_SetUnitFlag(tree, UNIT_FLAG_VERTEX_COLOR_SET, true);
    T_ASSERT(tf_tint(tree->s.number, &color));
    T_EQ(color.r, 10); T_EQ(color.g, 20); T_EQ(color.b, 30); T_EQ(color.a, 200);
}

/* SetUnitVertexColor's effect. */
static void tf_script(edict_t *unit, color32_t color) {
    unit->vertex_color = color;
    G_SetUnitFlag(unit, UNIT_FLAG_VERTEX_COLOR_SET | UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET, true);
}

static bool tf_is(edict_t const *unit, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    color32_t color;
    if (tf_tint(unit->s.number, &color) && color.r == r && color.g == g && color.b == b && color.a == a) return true;
    return printf("    tint %u %u %u %u\n", color.r, color.g, color.b, color.a), false;
}

static heroabilitystatus_t *tf_status(edict_t *unit, cstring_t buff) {
    return unit_applystatus(unit, &MAKE(status_application_t, .buff = buff, .level = 1, .duration = 5.0f));
}

static void tf_frame(edict_t *unit) { level.time += FRAMETIME, G_RunEntity(unit); }

/* Invisibility is half whatever alpha the script gave, 0 too, and shows the script's RGB. Afterwards the unit is whole:
 * the script's alpha is gone for good. */
TEST(wc3_tint_fades, a_state_draws_a_scripted_unit_at_its_own_alpha) {
    uint8_t const alphas[] = { 64, 0, 255 };
    FOR_LOOP(i, sizeof(alphas)) {
        edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
        tf_script(unit, MAKE(color32_t, 200, 100, 50, alphas[i]));
        T_ASSERT(tf_is(unit, 200, 100, 50, alphas[i]));
        tf_frame(unit);
        T_ASSERT(tf_is(unit, 200, 100, 50, alphas[i])); /* no state, so the script's alpha stays */
        unit->runtime.flags |= UNIT_BALANCE_GHOST_INVISIBLE;
        T_ASSERT(tf_is(unit, 200, 100, 50, 128));
        tf_frame(unit);
        T_ASSERT(tf_is(unit, 200, 100, 50, 128));
        unit->runtime.flags &= ~UNIT_BALANCE_GHOST_INVISIBLE;
        T_ASSERT(tf_is(unit, 200, 100, 50, 255));
    }
}

/* A colour set while the unit is invisible shows its RGB at once; its alpha never shows. */
TEST(wc3_tint_fades, a_script_colours_an_invisible_unit_without_its_alpha) {
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    unit->runtime.flags |= UNIT_BALANCE_GHOST_INVISIBLE;
    tf_frame(unit);
    tf_script(unit, TF_SCRIPT);
    T_ASSERT(tf_is(unit, 200, 100, 50, 128));
    tf_frame(unit);
    unit->runtime.flags &= ~UNIT_BALANCE_GHOST_INVISIBLE;
    T_ASSERT(tf_is(unit, 200, 100, 50, 255));
}

/* Banish's green takes the place of the script's RGB, also of one set meanwhile, which shows once Banish is over. */
TEST(wc3_tint_fades, banish_replaces_a_scripts_colour) {
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    heroabilitystatus_t *banish;
    tf_script(unit, MAKE(color32_t, 10, 20, 30, 64));
    T_NOT_NULL(banish = tf_status(unit, "BHbn"));
    T_ASSERT(tf_is(unit, 191, 255, 127, 128));
    tf_script(unit, TF_SCRIPT);
    T_ASSERT(tf_is(unit, 191, 255, 127, 128));
    tf_frame(unit);
    unit_removestatus(unit, banish, STATUS_REMOVE_SCRIPT);
    T_ASSERT(tf_is(unit, 200, 100, 50, 255));
}

TEST(wc3_tint_fades, a_phase_shifted_unit_comes_back_whole) {
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    heroabilitystatus_t *shift;
    tf_script(unit, TF_SCRIPT);
    T_NOT_NULL(shift = tf_status(unit, "Bpsh"));
    T_ASSERT(tf_is(unit, 200, 100, 50, 0));
    tf_frame(unit);
    unit_removestatus(unit, shift, STATUS_REMOVE_SCRIPT);
    T_ASSERT(tf_is(unit, 200, 100, 50, 255));
}

/* The owner's blue hides every other colour; Banish only halves it. An enemy sees the script's, like any unit's. */
TEST(wc3_tint_fades, an_illusions_blue_replaces_every_other_colour) {
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    unit->aiflags |= AI_ILLUSION;
    tf_script(unit, TF_SCRIPT);
    T_ASSERT(tf_is(unit, 19, 95, 255, 255));
    T_NOT_NULL(tf_status(unit, "BHbn"));
    T_ASSERT(tf_is(unit, 19, 95, 255, 128));
    unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    unit->aiflags |= AI_ILLUSION, unit->s.player = 1;
    tf_script(unit, TF_SCRIPT);
    T_ASSERT(tf_is(unit, 200, 100, 50, 64));
}

/* A change of form ends the script's alpha, and its RGB lasts until the next one (Bear Form and back, Stone Form and
 * back). A colour set between the two lasts through the second. */
TEST(wc3_tint_fades, a_new_type_keeps_a_scripts_rgb_once) {
    UnitUI_t const ui = { .tintRed = 50, .tintGreen = 100, .tintBlue = 200 };
    FOR_LOOP(again, 2) {
        edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
        unit->data.UnitUI = &ui;
        tf_script(unit, TF_SCRIPT);
        G_InitializeUnitVertexColor(unit);
        T_ASSERT(tf_is(unit, 200, 100, 50, 255));
        if (again) tf_script(unit, MAKE(color32_t, 10, 20, 30, 64));
        G_InitializeUnitVertexColor(unit);
        T_ASSERT(again ? tf_is(unit, 10, 20, 30, 255) : tf_is(unit, 50, 100, 200, 255));
    }
}

/* A state that draws the unit as its type changes leaves the new type's colour, as Burrow does. */
TEST(wc3_tint_fades, a_new_type_under_a_state_takes_its_own_colour) {
    UnitUI_t const ui = { .tintRed = 50, .tintGreen = 100, .tintBlue = 200 };
    edict_t *unit = tf_unit(MAKEFOURCC('h','f','o','o'));
    unit->data.UnitUI = &ui;
    tf_script(unit, TF_SCRIPT);
    unit->runtime.flags |= UNIT_BALANCE_GHOST_INVISIBLE;
    G_InitializeUnitVertexColor(unit);
    T_ASSERT(tf_is(unit, 50, 100, 200, 128));
}
#endif
