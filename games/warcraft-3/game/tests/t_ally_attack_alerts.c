#ifdef BZ_TESTS
/*
 * t_ally_attack_alerts.c — ally and own attack-alert rules measured in 1.29.2 (#2810).
 *
 * Measured across six retail 1.29.2 probes (docs/games/warcraft-3/alerts-and-minimap-pings.md):
 * - Allied non-buildings (Footman, Peasant, Hero, computer wave ally) stay silent under ordinary alliances
 *   (PASSIVE/HELP_REQUEST/HELP_RESPONSE/SHARED_VISION/SHARED_XP/SHARED_SPELLS/SHARED_CONTROL). They alert
 *   (AllyUnderAttackSound + red ping, no advisor text) only when owner->recipient also grants
 *   ALLIANCE_SHARED_ADVANCED_CONTROL alongside HELP_REQUEST (owner->recipient) and HELP_RESPONSE (recipient->owner).
 * - Allied buildings (Farm, Town Hall, Guard Tower, constructing Farm, rooted Ancient) alert
 *   (AllyTownUnderAttackSound + red ping, no advisor text) whenever HELP_REQUEST (owner->recipient) and
 *   HELP_RESPONSE (recipient->owner) are both set, regardless of ALLIANCE_PASSIVE or ALLIANCE_SHARED_VISION,
 *   for both enemy player and Neutral Hostile attackers.
 * - Town classification follows authored building status (isbldg) excluding uprooted Ancients, unaffected by
 *   runtime UnitAddType/UnitRemoveType(UNIT_TYPE_STRUCTURE).
 * - All four alert kinds (own unit, own town, ally unit, ally town) keep independent cooldowns and emit no
 *   advisor text.
 */
#include "t_utils.h"

static unsigned aaa_pings, aaa_own_unit, aaa_own_town, aaa_ally_unit, aaa_ally_town;
static edict_t *aaa_listener;

static int aaa_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    if (!strcmp(alias, "AaaOwnUnit#0")) return 80;
    if (!strcmp(alias, "AaaOwnTown#0")) return 81;
    if (!strcmp(alias, "AaaAllyUnit#0")) return 82;
    if (!strcmp(alias, "AaaAllyTown#0")) return 83;
    return 0;
}

static void aaa_sound_policy(vec3_t const *origin, edict_t *recipient, int channel, int index, float volume,
                             float attenuation, float offset, soundPolicy_t const *policy) {
    (void)volume; (void)offset; (void)policy;
    if (origin || attenuation || recipient != aaa_listener || channel != (CHAN_OWNER | CHAN_RELIABLE)) return;
    if (index == 80) aaa_own_unit++;
    if (index == 81) aaa_own_town++;
    if (index == 82) aaa_ally_unit++;
    if (index == 83) aaa_ally_town++;
}

static void aaa_ping(edict_t *recipient, vec2_t const *origin, float duration, color32_t color, uint32_t flags) {
    (void)origin; (void)duration; (void)color;
    if (recipient == aaa_listener && (flags & MINIMAP_PING_ALERT) && (flags & MINIMAP_PING_REMEMBER))
        aaa_pings++;
}

typedef struct {
    gameTestMedia_t media;
    __typeof__(gi.MinimapPing) ping;
    stbIniCache_t theme;
    slkTestData_t *sound_rows, *saved_sound_rows;
} aaaFix_t;

static void aaa_clear_counts(void) {
    aaa_pings = aaa_own_unit = aaa_own_town = aaa_ally_unit = aaa_ally_town = 0;
}

static void aaa_begin(aaaFix_t *fix) {
    static char const sound_rows[] =
        "C;Y1;X1;K\"SoundLabel\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"AaaOwnUnit\"\nC;X2;K\"u.wav\"\nC;X3;K\"Test\\\"\nC;X4;K127\n"
        "C;Y3;X1;K\"AaaOwnTown\"\nC;X2;K\"t.wav\"\nC;X3;K\"Test\\\"\nC;X4;K127\n"
        "C;Y4;X1;K\"AaaAllyUnit\"\nC;X2;K\"au.wav\"\nC;X3;K\"Test\\\"\nC;X4;K127\n"
        "C;Y5;X1;K\"AaaAllyTown\"\nC;X2;K\"at.wav\"\nC;X3;K\"Test\\\"\nC;X4;K127\nE\n";
    fix->media = game_test_media;
    fix->ping = gi.MinimapPing;
    reset_entities();
    setup_test_world();
    InitUnitData();
    fix->theme = game.config.theme;
    fix->sound_rows = parse_slk_string(sound_rows);
    fix->saved_sound_rows = G_SetSLKRows("UISounds", fix->sound_rows);
    game.config.theme = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.theme,
        "[Human]\nUnderAttackSound=AaaOwnUnit\nTownAttackSound=AaaOwnTown\n"
        "AllyUnderAttackSound=AaaAllyUnit\nAllyTownUnderAttackSound=AaaAllyTown\n"));
    game_test_media.SoundIndexAlias = aaa_sound_index;
    game_test_media.SoundPolicy = aaa_sound_policy;
    gi.MinimapPing = aaa_ping;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    ((mapInfo_t *)level.mapinfo)->players[2].playerType = kPlayerTypeComputer;
    FOR_LOOP(i, 3) {
        game.clients[i].ps.number = i;
        game.clients[i].ps.race = kPlayerRaceHuman;
        game.clients[i].connected = (i == 0);
        game.clients[i].camera.state.position = (vec2_t){ 0.0f, 0.0f };
        g_edicts[i].client = &game.clients[i];
        memset(&game.clients[i].message, 0, sizeof(game.clients[i].message));
        memset(&game.clients[i].message_log, 0, sizeof(game.clients[i].message_log));
    }
    strlcpy(game.clients[1].jass.name, "AllyComp", sizeof(game.clients[1].jass.name));
    game.clients[1].ps.name = game.clients[1].jass.name;
    game.constants.attackNotifyDelay = 30.0f;
    game.constants.attackNotifyRange = 1250.0f;
    level.time = 1000;
    G_ResetAttackAlerts();
    aaa_listener = &g_edicts[0];
    aaa_clear_counts();
}

static void aaa_end(aaaFix_t *fix) {
    gi.MinimapPing = fix->ping;
    game_test_media = fix->media;
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = fix->theme;
    G_SetSLKRows("UISounds", fix->saved_sound_rows);
    free_slk_rows(fix->sound_rows);
    G_ResetAttackAlerts();
    reset_entities();
    setup_test_world();
}

static void aaa_set_full_ordinary_ally(uint32_t a, uint32_t b, bool shared_ctrl) {
    static PLAYERALLIANCE const flags[] = {
        ALLIANCE_PASSIVE, ALLIANCE_HELP_REQUEST, ALLIANCE_HELP_RESPONSE,
        ALLIANCE_SHARED_XP, ALLIANCE_SHARED_SPELLS, ALLIANCE_SHARED_VISION,
    };
    FOR_LOOP(i, sizeof(flags) / sizeof(*flags)) {
        G_SetPlayerAlliance(&game.clients[a].ps, &game.clients[b].ps, flags[i], true);
        G_SetPlayerAlliance(&game.clients[b].ps, &game.clients[a].ps, flags[i], true);
    }
    if (shared_ctrl) {
        G_SetPlayerAlliance(&game.clients[a].ps, &game.clients[b].ps, ALLIANCE_SHARED_CONTROL, true);
        G_SetPlayerAlliance(&game.clients[b].ps, &game.clients[a].ps, ALLIANCE_SHARED_CONTROL, true);
    }
}

TEST(wc3_ally_attack_alerts, ordinary_allied_units_heroes_and_workers_stay_silent) {
    aaaFix_t fix;
    static uint32_t const unit_ids[] = {
        MAKEFOURCC('h','f','o','o'),
        MAKEFOURCC('H','p','a','l'),
        MAKEFOURCC('h','p','e','a'),
    };
    aaa_begin(&fix);
    aaa_set_full_ordinary_ally(1, 0, true);
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3000.0f);
    edict_t *creep = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3100.0f);
    enemy->s.player = 2;
    creep->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    FOR_LOOP(i, sizeof(unit_ids) / sizeof(*unit_ids)) {
        edict_t *victim = alloc_test_unit(unit_ids[i], 3000.0f, 3000.0f);
        victim->s.player = 1;
        G_WC3_AttackAlert(victim, enemy);
        G_WC3_AttackAlert(victim, creep);
    }
    T_EQ(aaa_pings, 0u);
    T_EQ(aaa_ally_unit, 0u);
    T_EQ(aaa_ally_town, 0u);
    T_ASSERT(!game.clients[0].message.lines[0].inuse);
    T_EQ(game.clients[0].message_log.count, 0u);
    aaa_end(&fix);
}

TEST(wc3_ally_attack_alerts, allied_unit_alerts_only_with_advanced_control_and_both_help_flags_without_text) {
    aaaFix_t fix;
    aaa_begin(&fix);
    edict_t *foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3000.0f);
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 3000.0f, 3100.0f);
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3000.0f);
    foot->s.player = hero->s.player = 1;
    enemy->s.player = 2;

    /* SHARED_ADVANCED_CONTROL without help flags stays silent. */
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_SHARED_ADVANCED_CONTROL, true);
    G_WC3_AttackAlert(foot, enemy);
    T_EQ(aaa_pings, 0u);
    T_EQ(aaa_ally_unit, 0u);

    /* Adding HELP_REQUEST alone without reciprocal HELP_RESPONSE stays silent. */
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_HELP_REQUEST, true);
    G_WC3_AttackAlert(foot, enemy);
    T_EQ(aaa_pings, 0u);
    T_EQ(aaa_ally_unit, 0u);

    /* Minimal measured set: HELP_REQUEST + SHARED_ADVANCED_CONTROL (owner->recipient) and HELP_RESPONSE (recipient->owner). */
    G_SetPlayerAlliance(&game.clients[0].ps, &game.clients[1].ps, ALLIANCE_HELP_RESPONSE, true);
    G_WC3_AttackAlert(foot, enemy);
    T_EQ(aaa_pings, 1u);
    T_EQ(aaa_ally_unit, 1u);
    T_ASSERT(!game.clients[0].message.lines[0].inuse);
    T_EQ(game.clients[0].message_log.count, 0u);

    /* Ally Hero uses the same AllyUnderAttackSound path once cooldown clears. */
    level.time += 20000;
    G_WC3_AttackAlert(hero, enemy);
    T_EQ(aaa_pings, 2u);
    T_EQ(aaa_ally_unit, 2u);
    T_ASSERT(!game.clients[0].message.lines[0].inuse);
    aaa_end(&fix);
}

TEST(wc3_ally_attack_alerts, allied_buildings_require_help_request_and_help_response_not_passive_or_vision) {
    aaaFix_t fix;
    aaa_begin(&fix);
    edict_t *farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, 3000.0f);
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 3000.0f, 3200.0f);
    edict_t *barracks = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 3000.0f, 3400.0f);
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3000.0f);
    edict_t *creep = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3200.0f);
    farm->s.player = hall->s.player = barracks->s.player = 1;
    enemy->s.player = 2;
    creep->s.player = PLAYER_NEUTRAL_AGGRESSIVE;

    /* Only HELP_REQUEST (no HELP_RESPONSE) -> silent. */
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_HELP_REQUEST, true);
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_SHARED_VISION, true);
    G_SetPlayerAlliance(&game.clients[0].ps, &game.clients[1].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[0].ps, &game.clients[1].ps, ALLIANCE_SHARED_VISION, true);
    G_WC3_AttackAlert(hall, enemy);
    T_EQ(aaa_pings, 0u);
    T_EQ(aaa_ally_town, 0u);

    /* Only HELP_RESPONSE (no HELP_REQUEST) -> silent. */
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_HELP_REQUEST, false);
    G_SetPlayerAlliance(&game.clients[0].ps, &game.clients[1].ps, ALLIANCE_HELP_RESPONSE, true);
    G_WC3_AttackAlert(hall, enemy);
    T_EQ(aaa_pings, 0u);
    T_EQ(aaa_ally_town, 0u);

    /* Both HELP_REQUEST and HELP_RESPONSE, with neither PASSIVE nor SHARED_VISION -> alerts for Farm, Town Hall, Tower, and Neutral Hostile. */
    memset(level.alliances, 0, sizeof(level.alliances));
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_HELP_REQUEST, true);
    G_SetPlayerAlliance(&game.clients[0].ps, &game.clients[1].ps, ALLIANCE_HELP_RESPONSE, true);
    G_WC3_AttackAlert(farm, enemy);
    T_EQ(aaa_pings, 1u);
    T_EQ(aaa_ally_town, 1u);

    level.time += 20000;
    G_WC3_AttackAlert(hall, creep);
    T_EQ(aaa_pings, 2u);
    T_EQ(aaa_ally_town, 2u);

    level.time += 20000;
    G_WC3_AttackAlert(barracks, enemy);
    T_EQ(aaa_pings, 3u);
    T_EQ(aaa_ally_town, 3u);

    /* If the recipient itself is the attacker (no PASSIVE), do not self-alert as an ally under attack. */
    level.time += 20000;
    edict_t *self_atk = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3400.0f);
    self_atk->s.player = 0;
    G_WC3_AttackAlert(barracks, self_atk);
    T_EQ(aaa_pings, 3u);
    T_EQ(aaa_ally_town, 3u);
    T_ASSERT(!game.clients[0].message.lines[0].inuse);
    aaa_end(&fix);
}

TEST(wc3_ally_attack_alerts, town_classifier_follows_isbldg_and_root_state_not_runtime_unit_type) {
    aaaFix_t fix;
    aaa_begin(&fix);
    aaa_set_full_ordinary_ally(1, 0, false);
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3000.0f);
    enemy->s.player = 2;

    /* Own Footman with runtime UNIT_TYPE_STRUCTURE stays a unit alert; ally stays silent. */
    edict_t *own_foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3000.0f);
    edict_t *ally_foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3100.0f);
    own_foot->s.player = 0;
    ally_foot->s.player = 1;
    own_foot->script_unit_types |= (1u << WC3_UNIT_TYPE_STRUCTURE);
    ally_foot->script_unit_types |= (1u << WC3_UNIT_TYPE_STRUCTURE);
    G_WC3_AttackAlert(own_foot, enemy);
    G_WC3_AttackAlert(ally_foot, enemy);
    T_EQ(aaa_own_unit, 1u);
    T_EQ(aaa_own_town, 0u);
    T_EQ(aaa_ally_town, 0u);
    T_EQ(aaa_pings, 1u);

    /* Own & ally Farm with runtime UNIT_TYPE_STRUCTURE removed stay town alerts. Each stands far from the other alerts:
     * near a waiting one it would stay silent (#2867, t_attack_alert_range.c). */
    edict_t *own_farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, -3000.0f);
    edict_t *ally_farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), -3000.0f, 3000.0f);
    own_farm->s.player = 0;
    ally_farm->s.player = 1;
    own_farm->script_unit_types_removed |= (1u << WC3_UNIT_TYPE_STRUCTURE);
    ally_farm->script_unit_types_removed |= (1u << WC3_UNIT_TYPE_STRUCTURE);
    G_WC3_AttackAlert(own_farm, enemy);
    G_WC3_AttackAlert(ally_farm, enemy);
    T_EQ(aaa_own_town, 1u);
    T_EQ(aaa_ally_town, 1u);
    T_EQ(aaa_pings, 3u);

    /* Uprooted Night Elf Ancient is not a town alert (silent for ordinary ally); rooted Ancient is. */
    level.time += 20000;
    static UnitAbilities_t const aaa_root_abils = { .abilList = "Aroo" };
    edict_t *tree = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, 3400.0f);
    tree->s.player = 1;
    tree->data.UnitAbilities = &aaa_root_abils;
    ancientRoot_t *root = G_AddAncientRoot(tree);
    T_ASSERT(root != NULL);
    root->ability = MAKEFOURCC('A','r','o','o');
    root->unit_type = tree->class_id;
    root->mode = ANCIENT_UPROOTED;
    T_ASSERT(S_AncientHasRootAbility(tree));
    T_ASSERT(!S_AncientIsRooted(tree));
    G_WC3_AttackAlert(tree, enemy);
    T_EQ(aaa_ally_town, 1u);
    T_EQ(aaa_pings, 3u);

    root->mode = ANCIENT_ROOTED;
    T_ASSERT(S_AncientIsRooted(tree));
    G_WC3_AttackAlert(tree, enemy);
    T_EQ(aaa_ally_town, 2u);
    T_EQ(aaa_pings, 4u);
    aaa_end(&fix);
}

TEST(wc3_ally_attack_alerts, all_four_alert_kinds_keep_independent_cooldowns) {
    aaaFix_t fix;
    aaa_begin(&fix);
    aaa_set_full_ordinary_ally(1, 0, false);
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[0].ps, ALLIANCE_SHARED_ADVANCED_CONTROL, true);

    edict_t *own_foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000.0f, 3000.0f);
    edict_t *own_farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 3000.0f, -3000.0f);
    edict_t *ally_foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -3000.0f, 3000.0f);
    edict_t *ally_farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), -3000.0f, -3000.0f);
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100.0f, 3000.0f);
    own_foot->s.player = own_farm->s.player = 0;
    ally_foot->s.player = ally_farm->s.player = 1;
    enemy->s.player = 2;

    G_WC3_AttackAlert(own_foot, enemy);
    level.time += 1000;
    G_WC3_AttackAlert(own_farm, enemy);
    level.time += 1000;
    G_WC3_AttackAlert(ally_foot, enemy);
    level.time += 1000;
    G_WC3_AttackAlert(ally_farm, enemy);

    T_EQ(aaa_own_unit, 1u);
    T_EQ(aaa_own_town, 1u);
    T_EQ(aaa_ally_unit, 1u);
    T_EQ(aaa_ally_town, 1u);
    T_EQ(aaa_pings, 4u);
    aaa_end(&fix);
}
#endif
