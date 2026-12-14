#ifdef BZ_TESTS
/*
 * t_lightning_fog.c — a lightning beam reaches a player who sees one of its ends (#2204, #2138,
 * docs/architecture/fog-leaks.md). The game datagram carried every beam with both end points to every client, and an
 * attached beam is re-aimed each frame, so a Chain Lightning or a drain between two units in fog showed where both
 * stood. A beam one end of which is seen is still sent: whether 1.29.2 draws it is not measured.
 */
#include "t_utils.h"
#include "games/warcraft-3/common/weather.h"

#define LGF_SIGHT 600.0f // world units; the viewer's one unit sees this far from the origin
#define LGF_NEAR 300.0f  // world units; inside that sight
#define LGF_FAR 2000.0f  // world units; far outside it

static edict_t *lgf_unit(uint32_t player, float x, float sight) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->svflags |= SVF_MONSTER, unit->s.player = player;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    return unit;
}

/* A beam between two units, attached at both ends as a spell's is. */
static gLightning_t *lgf_beam(edict_t const *from, edict_t const *to) {
    gLightning_t *beam = G_LightningAdd(&(lightningAddParams_t){ .effect_id = MAKEFOURCC('C','L','P','B'),
        .source = &from->s.origin, .target = &to->s.origin, .color = COLOR32_WHITE });
    G_LightningAttach(beam, from, to);
    return beam;
}

/* The beams the client of `clent` is sent this frame. */
static uint32_t lgf_sent(edict_t *clent) {
    static uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    uint16_t header, count = 0;
    uint32_t const size = G_WriteClientDatagram(clent, data, sizeof(data));
    T_ASSERT(size >= sizeof(header));
    memcpy(&header, data, sizeof(header));
    if (!(header & BZ_GAME_DATAGRAM_LIGHTNING)) return 0;
    memcpy(&count, data + sizeof(header) + (header & BZ_GAME_DATAGRAM_COUNT_MASK) * sizeof(wc3WeatherEffect_t),
           sizeof(count));
    return count;
}

TEST(wc3_lightning_fog, a_beam_between_hidden_units_is_not_sent) {
    edict_t *seen, *hidden, *other;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(level.weather_effects, 0, sizeof(level.weather_effects));
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    g_edicts[0].client = &game.clients[0], g_edicts[0].inuse = true;
    game.clients[0].connected = true, game.clients[0].ps.number = 0;
    G_FowInit(); G_FowConnectPlayer(0); G_FowConnectPlayer(1);
    lgf_unit(0, 0, LGF_SIGHT);
    seen = lgf_unit(1, LGF_NEAR, 0);
    hidden = lgf_unit(1, LGF_FAR, 0);
    other = lgf_unit(1, LGF_FAR + 200.0f, 0);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, hidden));
    lgf_beam(hidden, other);
    T_EQ(lgf_sent(&g_edicts[0]), 0u); /* it went with both ends, re-aimed each frame, to a player who sees neither */
    T_EQ(lgf_sent(NULL), 1u);         /* a recorder's full view still gets it */
    lgf_beam(seen, hidden);
    T_EQ(lgf_sent(&g_edicts[0]), 1u); /* one end seen: unchanged until measured */
    hidden->s.origin.x = hidden->s.origin2.x = LGF_NEAR, other->s.origin.x = other->s.origin2.x = LGF_NEAR + 50.0f;
    G_FowUpdate();
    T_EQ(lgf_sent(&g_edicts[0]), 2u); /* the first beam comes back with its units */
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    game.clients[0].connected = false;
    G_FowShutdown();
}

#endif
