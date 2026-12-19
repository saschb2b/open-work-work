#ifdef BZ_TESTS
/*
 * t_attack_alert_range.c: how near to the view an attack stays silent (#2867), and that UnitIgnoreAlarm does not
 * silence an alert (#2868). Measured in 1.29.2 with tools/parity/probes/attack-alert-range.j and ignore-alarm-alert.j
 * (docs/games/warcraft-3/alerts-and-minimap-pings.md#how-near-an-attack-stays-silent).
 */
#include "t_utils.h"

static unsigned arg_count;

static void arg_ping(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    (void)ent; (void)position; (void)duration; (void)color; (void)flags;
    arg_count++;
}

/* Whether player 0, looking at (0, 0), gets an alert for a hit on `victim` at `x`, `y`. */
static bool ARG_Alerts(edict_t *victim, edict_t *attacker, float x, float y) {
    unsigned const before = arg_count;
    victim->s.origin2 = MAKE(vec2_t, x, y);
    G_ResetAttackAlerts();
    G_WC3_AttackAlert(victim, attacker);
    return arg_count != before;
}

static void ARG_Begin(edict_t **victim, edict_t **attacker, uint32_t victim_id) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    game.clients[0].ps.number = 0, game.clients[0].connected = true, g_edicts[0].client = &game.clients[0];
    game.clients[0].camera.state.position = (vec2_t){ 0.0f, 0.0f };
    game.constants.attackNotifyRange = 1250.0f, game.constants.attackNotifyDelay = 30.0f;
    *victim = alloc_test_unit(victim_id, 3000.0f, 3000.0f);
    *attacker = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3080.0f, 3000.0f);
    (*victim)->s.player = 0, (*attacker)->s.player = 1;
    gi.MinimapPing = arg_ping;
}

static void ARG_End(__typeof__(gi.MinimapPing) ping) {
    gi.MinimapPing = ping;
    game.clients[0].connected = false;
    G_ResetAttackAlerts();
    reset_entities(); setup_test_world();
}

/* 1.29.2 counts from the point the view looks at to the victim's edge, up to AttackNotifyRange and at most 1000: at 900
 * a Footman (collision 31) was silent at 931 and alerted at 935, at 1250 (stock) and 3000 at 1031 and 1035, and a Farm's
 * edge lies 72 out. East, north, south, west and north-east alike. */
TEST(wc3_attack_alert_range, an_attack_is_silent_to_its_edge_within_the_notify_range_and_at_most_1000) {
    static vec2_t const to[] = { { 1, 0 }, { 0, 1 }, { 0, -1 }, { -1, 0 }, { 0.70711f, 0.70711f } };
    static struct { float range, edge; } const rows[] = {
        { 500.0f, 500.0f }, { 900.0f, 900.0f }, { 1250.0f, 1000.0f }, { 3000.0f, 1000.0f },
    };
    static uint32_t const ids[] = { MAKEFOURCC('h','f','o','o'), MAKEFOURCC('h','h','o','u') };
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    UnitBalance_t *balance[2];
    float saved[2];
    edict_t *victim, *grunt;

    FOR_LOOP(u, 2) {
        ARG_Begin(&victim, &grunt, ids[u]);
        balance[u] = (UnitBalance_t *)G_UnitBalance(ids[u]);
        T_NOT_NULL(balance[u]); if (!balance[u]) return;
        saved[u] = balance[u]->collision, balance[u]->collision = u ? 72.0f : 31.0f;
        FOR_LOOP(r, sizeof(rows) / sizeof(*rows)) {
            float const line = rows[r].edge + G_UnitCollision(ids[u]);
            game.constants.attackNotifyRange = rows[r].range;
            FOR_LOOP(i, sizeof(to) / sizeof(*to)) {
                T_ASSERT(!ARG_Alerts(victim, grunt, to[i].x * (line - 1), to[i].y * (line - 1)));
                T_ASSERT(ARG_Alerts(victim, grunt, to[i].x * (line + 4), to[i].y * (line + 4)));
            }
        }
        balance[u]->collision = saved[u];
        ARG_End(ping);
    }
}

/* For 3 s after an alert an attack of another kind within 600 of it, to the victim's edge, is silent; a farther one
 * alerts at once, and after the 3 s the near one does too, though the first alert's own wait goes on (1.29.2 with a
 * Farm and a Footman, at AttackNotifyDelay 4 and 10 and AttackNotifyRange 600, 1250 and 2500 alike). */
TEST(wc3_attack_alert_range, for_three_seconds_nothing_near_the_last_alert_alerts) {
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;

    FOR_LOOP(i, 4) {
        bool const far = i & 1, farm_first = i & 2;
        edict_t *foot, *farm, *grunt, *first, *second;
        float line;
        ARG_Begin(&foot, &grunt, MAKEFOURCC('h','f','o','o'));
        farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, 3000.0f);
        farm->s.player = 0;
        first = farm_first ? farm : foot, second = farm_first ? foot : farm;
        line = 600.0f + G_UnitCollision(second->class_id);
        second->s.origin2.x = first->s.origin2.x + line + (far ? 3.0f : -3.0f);
        G_ResetAttackAlerts();
        arg_count = 0;
        G_WC3_AttackAlert(first, grunt);
        level.time = 1000 + 2750;
        G_WC3_AttackAlert(second, grunt);
        T_EQ(arg_count, far ? 2 : 1);
        level.time = 1000 + 3000;
        G_WC3_AttackAlert(second, grunt);
        T_EQ(arg_count, 2);
        ARG_End(ping);
    }
}

/* The same silence holds back a repeat whose own wait is shorter: at AttackNotifyDelay 2 (2.5 s to wait) 1.29.2 repeated
 * an alert every 3.1 s or so, not every 2.5 (#750). */
TEST(wc3_attack_alert_range, a_repeat_at_the_same_place_waits_three_seconds_at_least) {
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    edict_t *foot, *grunt;

    ARG_Begin(&foot, &grunt, MAKEFOURCC('h','f','o','o'));
    game.constants.attackNotifyDelay = 2.0f;
    G_ResetAttackAlerts();
    arg_count = 0;
    G_WC3_AttackAlert(foot, grunt);
    level.time = 1000 + 2600;
    G_WC3_AttackAlert(foot, grunt);
    T_EQ(arg_count, 1);
    level.time = 1000 + 3000;
    G_WC3_AttackAlert(foot, grunt);
    T_EQ(arg_count, 2);
    ARG_End(ping);
}

TEST(wc3_attack_alert_range, a_unit_that_ignores_the_alarm_still_alerts_its_owner) {
    static uint32_t const ids[] = { MAKEFOURCC('h','f','o','o'), MAKEFOURCC('h','h','o','u') };
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    edict_t *victim, *grunt;

    FOR_LOOP(i, sizeof(ids) / sizeof(*ids)) {
        ARG_Begin(&victim, &grunt, ids[i]);
        G_SetUnitFlag(victim, UNIT_FLAG_IGNORE_ALARM, true);
        T_ASSERT(ARG_Alerts(victim, grunt, 3000.0f, 3000.0f));
        ARG_End(ping);
    }
}

/* The native takes buildings only (World Editor: "This only affects buildings"): 1.29.2 answered true for a Farm and an
 * Orc Burrow, setting the flag or clearing it, and false for a Footman, a Grunt and an Ogre Warrior, whose flag stayed
 * clear. It returned true for every unit here and flagged them all. */
TEST(wc3_attack_alert_range, only_a_building_takes_the_ignore_alarm_flag) {
    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit foot = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit farm = CreateUnit(Player(0), 'hhou', 512.0, 0.0, 0.0)\n"
        "  call BJassAssert(not UnitIgnoreAlarm(foot, true), \"a Footman refuses\")\n"
        "  call BJassAssert(not UnitIgnoreAlarmToggled(foot), \"a Footman's flag\")\n"
        "  call BJassAssert(UnitIgnoreAlarm(farm, true), \"a Farm takes it\")\n"
        "  call BJassAssert(UnitIgnoreAlarmToggled(farm), \"a Farm's flag\")\n"
        "  call BJassAssert(UnitIgnoreAlarm(farm, false), \"a Farm gives it back\")\n"
        "  call BJassAssert(not UnitIgnoreAlarmToggled(farm), \"a Farm's cleared flag\")\n"
        "endfunction\n"));
    reset_entities(); setup_test_world();
}

#endif
