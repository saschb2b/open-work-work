#ifdef BZ_TESTS
/*
 * t_attack_alert_repeat.c — how soon an attack alert comes again, as in 1.29.2 (#750).
 *
 * Measured 2026-12-13 (tools/oww.py retail, the minimap shot every 0.26 s, docs/games/warcraft-3/
 * alerts-and-minimap-pings.md#how-often-an-attack-alerts): six Grunts hitting a Footman far from the camera alerted
 * again after 3.1, 6.3 and 12.7 s with a map AttackNotifyDelay of 2, 5 and 10, and after 18.2 to 18.7 s with 20, 30
 * (stock) and 50: an alert waits 1.25 times the delay, at most 18 s, and comes with the first hit after that. A Farm
 * attacked 5 s after the Footman alerted at once, and each kept its own rhythm. Here every alert waited the whole
 * delay, and a town alert waited for a unit alert's.
 */
#include "test.h"
#include "t_utils.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static uint32_t aar_count;
static vec2_t aar_at;

static void aar_ping(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    (void)ent; (void)duration; (void)color; (void)flags;
    aar_count++, aar_at = *position;
}
static void aar_configstring(uint32_t index, cstring_t value) { (void)index; (void)value; }

/* Player 0 human and connected, looking at the map's corner; player 1 attacks. Every ping is caught. */
static void AAR_Begin(float delay) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    game.clients[0].ps.number = 0, game.clients[0].connected = true, g_edicts[0].client = &game.clients[0];
    game.clients[0].camera.state.position = (vec2_t){ 0.0f, 0.0f };
    game.constants.attackNotifyRange = 1250.0f, game.constants.attackNotifyDelay = delay;
    G_ResetAttackAlerts();
    gi.MinimapPing = aar_ping, gi.configstring = aar_configstring;
    aar_count = 0;
}

static void AAR_End(__typeof__(gi.MinimapPing) ping, __typeof__(gi.configstring) configstring) {
    gi.MinimapPing = ping, gi.configstring = configstring;
    game.clients[0].connected = false;
    G_ResetAttackAlerts();
    reset_entities(); setup_test_world();
}

/* Hit `victim` at `ms` after the first alert. */
static void AAR_Hit(edict_t *victim, edict_t *attacker, uint32_t ms) {
    level.time = 1000 + ms;
    G_WC3_AttackAlert(victim, attacker);
}

TEST(wc3_attack_alert_repeat, an_alert_waits_five_quarters_of_the_delay_and_at_most_18_seconds) {
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    __typeof__(gi.configstring) configstring = gi.configstring;
    edict_t *foot, *grunt;

    AAR_Begin(30.0f);
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3000.0f);
    grunt = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3080.0f, 3000.0f);
    foot->s.player = 0, grunt->s.player = 1;
    AAR_Hit(foot, grunt, 0);
    T_EQ(aar_count, 1);
    AAR_Hit(foot, grunt, 17900);
    T_EQ(aar_count, 1);
    AAR_Hit(foot, grunt, 18000);
    T_EQ(aar_count, 2);
    /* Under the cap a map's own delay waits a quarter more: 10 s waits 12.5. */
    game.constants.attackNotifyDelay = 10.0f, aar_count = 0;
    G_ResetAttackAlerts();
    AAR_Hit(foot, grunt, 0);
    AAR_Hit(foot, grunt, 12400);
    T_EQ(aar_count, 1);
    AAR_Hit(foot, grunt, 12500);
    T_EQ(aar_count, 2);
    AAR_End(ping, configstring);
}

TEST(wc3_attack_alert_repeat, a_town_alert_does_not_wait_for_a_unit_alert) {
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    __typeof__(gi.configstring) configstring = gi.configstring;
    edict_t *foot, *farm, *grunt;

    AAR_Begin(30.0f);
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3000.0f);
    farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, -3000.0f);
    grunt = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3080.0f, 3000.0f);
    foot->s.player = farm->s.player = 0, grunt->s.player = 1;
    AAR_Hit(foot, grunt, 0);
    AAR_Hit(farm, grunt, 5000);
    T_EQ(aar_count, 2);
    T_FEQ(aar_at.y, farm->s.origin2.y, 0.001f);
    /* Each kind keeps its own wait: the Footman again at 18 s, the Farm at 23. */
    AAR_Hit(farm, grunt, 18000);
    T_EQ(aar_count, 2);
    AAR_Hit(foot, grunt, 18000);
    T_EQ(aar_count, 3);
    AAR_Hit(farm, grunt, 23000);
    T_EQ(aar_count, 4);
    AAR_End(ping, configstring);
}

#endif
