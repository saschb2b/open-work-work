#ifdef BZ_TESTS
/*
 * t_minimap_ping_kinds.c — each kind of minimap ping has 1.29.2's colour and lifetime (issue #574).
 *
 * Measured in retail 1.29.2 (Wine, the minimap recorded at 30 frames a second, Player 0 recoloured blue): a Farm that
 * finished showed a green ping for 1.53 s, an attacked Footman far from the camera a red one for 2.95 s (twice), an
 * Alt-click a blue one, the pinging player's colour, for 5.13 s, and PingMinimap green for 1.2 s at a duration of 1 and
 * 3.17 s at 3: each ping outlives its duration by about 0.2 s, so the durations are 1.35, 2.8 and 5 seconds. Green and
 * red are UI\MiscData.txt's [PingColor] PingColor=255,0,255,0 and PingAttackColor=255,255,0,0 (alpha first). Every
 * alert here was white or red for one second.
 */
#include "test.h"
#include "t_utils.h"
#include "games/warcraft-3/common/player_colors.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

/* A [PingColor] block of the test's own, so no stock colour can pass. */
static char const mpk_misc[] = "[PingColor]\nPingColor=255,10,200,30\nPingAttackColor=255,220,40,50\n";
/* Retail 1.29.2's own block. */
static char const mpk_stock_misc[] =
    "[PingColor]\nPingColor=255,0,255,0\nPingAttackColor=255,255,0,0\nPingAdvisorColor=255,255,255,0\n"
    "PingWaypointColor=255,255,255,255\n";

/* The pings the game sent: how many, and the last one's recipient, lifetime, colour and flags. */
static struct {
    uint32_t count, flags;
    edict_t *to;
    float duration;
    color32_t color;
} mpk;

static void mpk_ping(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    (void)position;
    mpk.count++; mpk.to = ent; mpk.duration = duration; mpk.color = color; mpk.flags = flags;
}
static void mpk_configstring(uint32_t index, cstring_t value) { (void)index; (void)value; }

/* Players 0 and 1 are connected humans; player 0 looks at the map's corner, far from anything a test attacks. */
typedef struct {
    stbIniCache_t misc;
    __typeof__(gi.MinimapPing) ping;
    __typeof__(gi.configstring) configstring;
    gameClient_t clients[2];
    gameClient_t *entity_client[2];
} mpkFix_t;

static bool mpk_begin(mpkFix_t *fix, cstring_t misc) {
    bool loaded;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(fix, 0, sizeof(*fix));
    FOR_LOOP(i, 2) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        fix->clients[i] = game.clients[i]; fix->entity_client[i] = g_edicts[i].client;
        game.clients[i].ps.number = i; game.clients[i].connected = true; g_edicts[i].client = &game.clients[i];
        game.clients[i].camera.state.position = (vec2_t){ 0.0f, 0.0f };
    }
    fix->misc = game.config.misc;
    game.config.misc = (stbIniCache_t){ 0 };
    loaded = Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    game.constants.attackNotifyRange = 1250.0f;
    G_ResetAttackAlerts();
    fix->ping = gi.MinimapPing; fix->configstring = gi.configstring;
    gi.MinimapPing = mpk_ping; gi.configstring = mpk_configstring;
    memset(&mpk, 0, sizeof(mpk));
    return loaded;
}

static void mpk_end(mpkFix_t *fix) {
    gi.MinimapPing = fix->ping; gi.configstring = fix->configstring;
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = fix->misc;
    FOR_LOOP(i, 2) game.clients[i] = fix->clients[i], g_edicts[i].client = fix->entity_client[i];
    G_ResetAttackAlerts();
    reset_entities(); setup_test_world();
}

static bool mpk_rgb(uint8_t r, uint8_t g, uint8_t b) {
    return mpk.color.r == r && mpk.color.g == g && mpk.color.b == b && mpk.color.a == 255;
}

/* A finished building pings its owner in PingColor for 1.35 seconds, and the ping is remembered for Space. */
TEST(wc3_minimap_ping, finished_building_pings_in_ping_color) {
    mpkFix_t fix;
    edict_t *farm;
    T_ASSERT(mpk_begin(&fix, mpk_misc));
    farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, 3000.0f);
    farm->s.player = 0;
    G_SendOwnerMinimapAlert(farm);
    T_EQ(mpk.count, 1);
    T_EQ(mpk.to, &g_edicts[0]);
    T_ASSERT(mpk_rgb(10, 200, 30));
    T_FEQ(mpk.duration, 1.35f, 0.001f);
    T_ASSERT(mpk.flags & MINIMAP_PING_REMEMBER);
    mpk_end(&fix);
}

/* An attack far from the camera pings in PingAttackColor for 2.8 seconds, whatever the owner's colour. */
TEST(wc3_minimap_ping, attack_alert_pings_in_ping_attack_color) {
    mpkFix_t fix;
    edict_t *victim, *attacker;
    T_ASSERT(mpk_begin(&fix, mpk_misc));
    victim = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3000.0f);
    attacker = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3080.0f, 3000.0f);
    victim->s.player = 0; attacker->s.player = 1;
    game.clients[0].ps.color = 1;
    G_WC3_AttackAlert(victim, attacker);
    T_EQ(mpk.count, 1);
    T_ASSERT(mpk_rgb(220, 40, 50));
    T_FEQ(mpk.duration, 2.8f, 0.001f);
    mpk_end(&fix);
}

/* An Alt-click pings in the pinging player's own colour for 5 seconds, also on an ally's minimap. */
TEST(wc3_minimap_ping, signal_pings_in_the_pinging_players_color) {
    mpkFix_t fix;
    cstring_t signal[] = { "signal" }, point[] = { "point", "100", "200" };
    uint32_t rgb;
    T_ASSERT(mpk_begin(&fix, mpk_misc));
    game.clients[0].ps.color = 1;
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
    rgb = WC3_PlayerColorRGB(WC3_PLAYER_COLORS_DEFAULT, 1);
    T_ASSERT(G_SignalCommand(&g_edicts[0], 1, signal));
    T_ASSERT(G_SignalCommand(&g_edicts[0], 3, point));
    T_EQ(mpk.count, 2);
    T_EQ(mpk.to, &g_edicts[1]);
    T_ASSERT(mpk_rgb((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb));
    T_FEQ(mpk.duration, 5.0f, 0.001f);
    mpk_end(&fix);
}

/* PingMinimap pings in PingColor for the duration the script gives. */
TEST(wc3_minimap_ping, jass_ping_minimap_is_ping_color) {
    mpkFix_t fix;
    T_ASSERT(mpk_begin(&fix, mpk_misc));
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call PingMinimap(100, 200, 3)\nendfunction\n"));
    T_ASSERT(mpk.count >= 1);
    T_ASSERT(mpk_rgb(10, 200, 30));
    T_FEQ(mpk.duration, 3.0f, 0.001f);
    mpk_end(&fix);
}

/* Retail's block: the finished building's ping is green, the attack's red. */
TEST(wc3_minimap_ping, stock_colors_are_green_and_red) {
    mpkFix_t fix;
    edict_t *farm, *attacker;
    T_ASSERT(mpk_begin(&fix, mpk_stock_misc));
    farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, 3000.0f);
    farm->s.player = 0;
    G_SendOwnerMinimapAlert(farm);
    T_ASSERT(mpk_rgb(0, 255, 0));
    attacker = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3080.0f, 3000.0f);
    attacker->s.player = 1;
    G_WC3_AttackAlert(farm, attacker);
    T_EQ(mpk.count, 2);
    T_ASSERT(mpk_rgb(255, 0, 0));
    mpk_end(&fix);
}

#endif
