#ifdef BZ_TESTS
/* t_tint_fades.c — the fades every viewer sees in the game datagram's tints (G_ClientVertexColor, issue #1269): Banish
 * and Spirit Walker's form at half alpha, Phase Shift at none, nothing for a unit without them, and scenery tinted
 * only by its authored colour, which the tint pass reads without asking doodads and destructables for statuses. */
#include "test.h"
#include "t_utils.h"

#define TF_OSPM MAKEFOURCC('o','s','p','m') // Spirit Walker's ethereal form, ethereal by unit type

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
    T_EQ(color.r, 255); T_EQ(color.g, 255); T_EQ(color.b, 255); T_EQ(color.a, 128);
    T_NOT_NULL(unit_applystatus(unit, &MAKE(status_application_t, .buff = "Bpsh", .level = 1, .duration = 5.0f)));
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.a, 0);
}

TEST(wc3_tint_fades, spirit_walker_form_fades_without_a_status) {
    edict_t *unit = tf_unit(TF_OSPM);
    color32_t color;
    T_ASSERT(!unit_findstatus(unit, MAKEFOURCC('B','H','b','n')));
    T_ASSERT(tf_tint(unit->s.number, &color));
    T_EQ(color.a, 128);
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
#endif
