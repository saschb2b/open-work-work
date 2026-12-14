#ifdef BZ_TESTS
/*
 * t_minimap_ping_sequences.c — which of Minimap-Ping.mdl's sequences each kind of minimap ping plays (#749).
 *
 * Measured 2026-12-13 in 1.29.2 (tools/oww.py retail, the minimap shot every 0.17 s, docs/games/warcraft-3/
 * alerts-and-minimap-pings.md#the-pings-model): PingMinimap's ping is the ring with four dots pulsing from its first
 * frame (Stand); an attack alert opens with red wedges converging from the minimap's corners (Birth) before that ring;
 * PingMinimapEx(..., true) shows a "!" that a large circle expands from (AllyPing Birth), then the "!" in a small
 * pulsing ring (AllyPing Stand). The game says which kind a ping is; the game's renderer picks the sequences.
 */
#include "test.h"
#include "t_utils.h"
#include "games/warcraft-3/common/minimap_render.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static uint32_t mps_flags, mps_count;

static void mps_ping(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    (void)ent; (void)position; (void)duration; (void)color;
    mps_count++, mps_flags = flags;
}
static void mps_configstring(uint32_t index, cstring_t value) { (void)index; (void)value; }

/* Players 0 and 1 connected, allied, both looking at the map's corner; every ping is caught. */
static void MPS_Begin(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.number = i, game.clients[i].connected = true, g_edicts[i].client = &game.clients[i];
        game.clients[i].camera.state.position = (vec2_t){ 0.0f, 0.0f };
    }
    game.constants.attackNotifyRange = 1250.0f;
    G_ResetAttackAlerts();
    gi.MinimapPing = mps_ping, gi.configstring = mps_configstring;
    mps_count = mps_flags = 0;
}

static void MPS_End(__typeof__(gi.MinimapPing) ping, __typeof__(gi.configstring) configstring) {
    gi.MinimapPing = ping, gi.configstring = configstring;
    FOR_LOOP(i, 2) game.clients[i].connected = false;
    G_ResetAttackAlerts();
    reset_entities(); setup_test_world();
}

TEST(wc3_minimap_ping_sequences, each_kind_of_ping_says_how_it_opens) {
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    __typeof__(gi.configstring) configstring = gi.configstring;
    cstring_t signal[] = { "signal" }, point[] = { "point", "100", "200" };
    edict_t *victim, *attacker, *farm;

    MPS_Begin();
    victim = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3000.0f);
    attacker = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3080.0f, 3000.0f);
    victim->s.player = 0, attacker->s.player = 1;
    G_WC3_AttackAlert(victim, attacker);
    T_EQ(mps_count, 1);
    T_ASSERT(mps_flags & MINIMAP_PING_ALERT);
    T_ASSERT(!(mps_flags & MINIMAP_PING_EXTRA_EFFECTS));
    farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, 3000.0f);
    farm->s.player = 0;
    G_SendOwnerMinimapAlert(farm);
    T_EQ(mps_count, 2);
    T_ASSERT(!(mps_flags & (MINIMAP_PING_ALERT | MINIMAP_PING_EXTRA_EFFECTS)));
    /* The Alt-click signal opens as PingMinimapEx's extra effects do. */
    T_ASSERT(G_SignalCommand(&g_edicts[0], 1, signal));
    T_ASSERT(G_SignalCommand(&g_edicts[0], 3, point));
    T_ASSERT(mps_flags & MINIMAP_PING_EXTRA_EFFECTS);
    T_ASSERT(!(mps_flags & MINIMAP_PING_ALERT));
    MPS_End(ping, configstring);
}

TEST(wc3_minimap_ping_sequences, the_renderer_opens_each_kind_with_its_birth) {
    wc3MinimapPingAnims_t anims = wc3_minimap_ping_anims(0);
    T_ASSERT(anims.birth == NULL);
    T_STREQ(anims.stand, "Stand");
    T_STREQ(anims.death, "Death");
    anims = wc3_minimap_ping_anims(MINIMAP_PING_ALERT | MINIMAP_PING_REMEMBER);
    T_STREQ(anims.birth, "Birth");
    T_STREQ(anims.stand, "Stand");
    T_STREQ(anims.death, "Death");
    anims = wc3_minimap_ping_anims(MINIMAP_PING_EXTRA_EFFECTS);
    T_STREQ(anims.birth, "AllyPing Birth");
    T_STREQ(anims.stand, "AllyPing Stand");
    T_STREQ(anims.death, "AllyPing Death"); /* each fades out past its duration (#749, test_renderer_minimap_ping) */
}

#endif
