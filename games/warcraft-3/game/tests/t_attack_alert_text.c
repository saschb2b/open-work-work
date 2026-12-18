#ifdef BZ_TESTS
#include "t_utils.h"

static unsigned attack_text_pings, attack_text_unit_sounds, attack_text_town_sounds;
static edict_t *attack_text_listener;

static int attack_text_sound_index(cstring_t path, cstring_t alias) {
    if (!strcmp(alias, "TestAlertUnit#0")) return 70;
    if (!strcmp(alias, "TestAlertTown#0")) return 71;
    return 0;
}

static void attack_text_sound(vec3_t const *origin, edict_t *recipient, int channel, int index, float volume,
                              float attenuation, float offset, soundPolicy_t const *policy) {
    if (origin || attenuation || recipient != attack_text_listener || channel != (CHAN_OWNER | CHAN_RELIABLE)) return;
    if (index == 70) attack_text_unit_sounds++;
    if (index == 71) attack_text_town_sounds++;
}

static void attack_text_ping(edict_t *recipient, vec2_t const *origin, float duration, color32_t color, uint32_t flags) {
    if (recipient == attack_text_listener && flags & MINIMAP_PING_ALERT && flags & MINIMAP_PING_REMEMBER)
        attack_text_pings++;
}

TEST(wc3_attack_alert_text, remote_unit_and_town_keep_existing_text_and_owner_alerts) {
    static char const sound_rows[] =
        "C;Y1;X1;K\"SoundLabel\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestAlertUnit\"\nC;X2;K\"unit.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\n"
        "C;Y3;X1;K\"TestAlertTown\"\nC;X2;K\"town.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\nE\n";
    gameTestMedia_t const saved_media = game_test_media;
    __typeof__(gi.MinimapPing) const saved_ping = gi.MinimapPing;
    reset_entities();
    setup_test_world();
    InitUnitData();
    stbIniCache_t const saved_theme = game.config.theme;
    slkTestData_t *sound_rows_storage = parse_slk_string(sound_rows);
    slkTestData_t *saved_sound_rows = G_SetSLKRows("UISounds", sound_rows_storage);
    game.config.theme = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.theme,
        "[Human]\nUnderAttackSound=TestAlertUnit\nTownAttackSound=TestAlertTown\nAllyTownUnderAttackSound=TestAlertTown\n"));
    game_test_media.SoundIndexAlias = attack_text_sound_index;
    game_test_media.SoundPolicy = attack_text_sound;
    gi.MinimapPing = attack_text_ping;
    attack_text_pings = attack_text_unit_sounds = attack_text_town_sounds = 0;

    gameClient_t *owner = &game.clients[0];
    attack_text_listener = &g_edicts[0];
    owner->connected = true;
    owner->ps.race = kPlayerRaceHuman;
    owner->camera.state.position = (vec2_t){0};
    memset(&owner->message, 0, sizeof(owner->message));
    memset(&owner->message_log, 0, sizeof(owner->message_log));
    game.constants.attackNotifyDelay = 30;
    game.constants.attackNotifyRange = 1250;
    level.time = 1000;
    UI_ShowText(attack_text_listener, NULL, "Script message", 20);
    T_STREQ(owner->message.lines[0].text, "Script message");
    T_EQ(owner->message_log.count, 1u);

    edict_t *footman = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 3000, 0);
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 3000, 1000);
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 3100, 0);
    footman->s.player = hall->s.player = 0;
    enemy->s.player = 1;
    T_ASSERT(G_UnitIsBuilding(hall->class_id));
    G_WC3_AttackAlert(footman, enemy);
    T_STREQ(owner->message.lines[0].text, "Script message");
    T_EQ(attack_text_unit_sounds, 1u);
    T_EQ(attack_text_pings, 1u);
    G_WC3_AttackAlert(footman, enemy);
    T_EQ(attack_text_unit_sounds, 1u);
    T_EQ(attack_text_pings, 1u);

    level.time = 2000;
    unit_die(footman, NULL);
    T_STREQ(owner->message.lines[0].text, "Script message");
    T_EQ(attack_text_pings, 1u);
    G_WC3_AttackAlert(hall, enemy);
    T_STREQ(owner->message.lines[0].text, "Script message");
    T_EQ(attack_text_town_sounds, 1u);
    T_EQ(attack_text_pings, 2u);
    T_EQ(owner->message_log.count, 1u);

    gameClient_t *ally = &game.clients[2];
    attack_text_listener = &g_edicts[2];
    ally->connected = true;
    ally->ps.race = kPlayerRaceHuman;
    ally->camera.state.position = (vec2_t){0};
    memset(&ally->message, 0, sizeof(ally->message));
    memset(&ally->message_log, 0, sizeof(ally->message_log));
    G_SetPlayerAlliance(&owner->ps, &ally->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&owner->ps, &ally->ps, ALLIANCE_HELP_REQUEST, true);
    G_SetPlayerAlliance(&ally->ps, &owner->ps, ALLIANCE_HELP_RESPONSE, true);
    G_WC3_AttackAlert(hall, enemy);
    T_ASSERT(!ally->message.lines[0].inuse);
    T_EQ(ally->message_log.count, 0u);
    T_EQ(attack_text_town_sounds, 2u);
    T_EQ(attack_text_pings, 3u);

    gi.MinimapPing = saved_ping;
    game_test_media = saved_media;
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = saved_theme;
    G_SetSLKRows("UISounds", saved_sound_rows);
    free_slk_rows(sound_rows_storage);
    G_ResetAttackAlerts();
}
#endif
