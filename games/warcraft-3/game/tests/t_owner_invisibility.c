#ifdef BZ_TESTS
/* t_owner_invisibility.c — how translucent a player sees their own invisible unit (#2216). 1.29.2 draws a Footman
 * with Permanent Invisibility or Ghost, a Wind Walking Blademaster and a Footman under Invisibility at 0.56-0.60 of
 * its visible colour for its owner (tools/parity/probes/invis-owner-alpha.j); we drew all of them at 0.35. */
#include "test.h"
#include "t_utils.h"

/* The tint the datagram gives `number` for player 0, or false without one. */
static bool oi_tint(uint32_t number, color32_t *out) {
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

TEST(wc3_owner_invisibility, the_owner_sees_a_ghost_footman_at_retails_alpha) {
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','g','h','o'));
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    edict_t *unit;
    color32_t color;
    reset_entities(), setup_test_world(), level.time = 1000;
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER;
    G_InitUnitState(unit);
    T_ASSERT(!oi_tint(unit->s.number, &color));
    T_ASSERT(S_AbilityMessage(unit, A_UNIT_INIT, &call));
    T_ASSERT(S_UnitHasInvisibilityState(unit));
    T_ASSERT(oi_tint(unit->s.number, &color));
    T_EQ(color.r, 255); T_EQ(color.g, 255); T_EQ(color.b, 255);
    T_EQ(color.a, 148);
}
#endif
