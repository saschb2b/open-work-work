#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

enum { MOW_HAUNTED_LOW = 83, MOW_HAUNTED_COLLAPSE, MOW_ENTANGLED_LOW, MOW_ENTANGLED_COLLAPSE, MOW_WORLD };

static unsigned mow_voices[2][4];
static unsigned mow_bad_routing;

static int mow_index(cstring_t path, cstring_t alias) {
    static cstring_t const labels[] = { "HauntedLow#0", "HauntedCollapse#0", "EntangledLow#0", "EntangledCollapse#0" };
    FOR_LOOP(i, sizeof(labels) / sizeof(*labels))
        if (!strcmp(alias, labels[i])) return MOW_HAUNTED_LOW + i;
    return 0;
}

static void mow_emit(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                     float offset, soundPolicy_t const *policy) {
    if (index < MOW_HAUNTED_LOW || index >= MOW_WORLD) return;
    if (origin || attenuation || channel != (CHAN_OWNER | CHAN_RELIABLE) || !ent || !ent->client ||
        ent->client->ps.number >= 2) {
        mow_bad_routing++;
        return;
    }
    mow_voices[ent->client->ps.number][index - MOW_HAUNTED_LOW]++;
}

static edict_t *mow_mine(uint32_t type, UnitAbilities_t const *abilities, uint32_t owner) {
    edict_t *mine = alloc_test_unit(type, 0, 0);
    mine->data.UnitAbilities = abilities;
    mine->s.player = owner;
    mine->health.value = mine->health.max_value = 1200;
    mine->die = unit_die;
    return mine;
}

TEST(wc3_mine_overlay_warnings, stock_overlays_warn_the_owner_and_eligible_listener_at_extraction) {
    static UnitAbilities_t const ordinary = { .abilList = "Agld" };
    static UnitAbilities_t const haunted = { .abilList = "Abgm" };
    static UnitAbilities_t const entangled = { .abilList = "Aegm,Aenc" };
    static UnitAbilities_t const acolyte = { .abilList = "Aaha" };
    static char const abilities[] =
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\n"
        "C;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\nC;X7;K\"Rng1\"\n"
        "C;Y2;X1;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K5\n"
        "C;Y3;X1;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K1\nC;X6;K200\n"
        "C;Y4;X1;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K10\nC;X4;K1\n"
        "C;Y5;X1;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K1\n"
        "C;Y6;X1;K\"Aaha\"\nC;X2;K\"Aaha\"\nC;X7;K200\nE\n";
    static char const sounds[] =
        "C;Y1;X1;K\"SoundLabel\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"HauntedLow\"\nC;X2;K\"low-u.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K105\n"
        "C;Y3;X1;K\"HauntedCollapse\"\nC;X2;K\"collapse-u.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\n"
        "C;Y4;X1;K\"EntangledLow\"\nC;X2;K\"low-e.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K105\n"
        "C;Y5;X1;K\"EntangledCollapse\"\nC;X2;K\"collapse-e.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\nE\n";
    gameTestMedia_t const media = game_test_media;
    stbIniCache_t const theme = game.config.theme;
    slkTestData_t *ability_rows = parse_slk_string(abilities);
    slkTestData_t *sound_rows = parse_slk_string(sounds);

    reset_entities();
    setup_test_world();
    slkTestData_t *old_abilities = G_SetSLKRows("AbilityData", ability_rows);
    slkTestData_t *old_sounds = G_SetSLKRows("UISounds", sound_rows);
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][1] = (1u << ALLIANCE_PASSIVE) | (1u << ALLIANCE_SHARED_ADVANCED_CONTROL);
    FOR_LOOP(i, 3) {
        game.clients[i].connected = true;
        game.clients[i].ps.race = kPlayerRaceHuman;
    }
    game.config.theme = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.theme,
        "[Undead]\nGoldMineLowSound=HauntedLow\nGoldMineCollapseSound=HauntedCollapse\n"
        "[NightElf]\nGoldMineLowSound=EntangledLow\nGoldMineCollapseSound=EntangledCollapse\n"));
    game_test_media.SoundIndexAlias = mow_index;
    game_test_media.SoundPolicy = mow_emit;
    memset(mow_voices, 0, sizeof(mow_voices));
    mow_bad_routing = 0;

    FOR_LOOP(kind, 2) {
        level.time = 0;
        level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
        edict_t *base = mow_mine(FS_SLKKey("ngol"), &ordinary, PLAYER_NEUTRAL_PASSIVE);
        edict_t *mine = kind == 0 ? mow_mine(FS_SLKKey("ugol"), &haunted, 1)
                                 : mow_mine(FS_SLKKey("egol"), &entangled, 1);
        edict_t *worker = alloc_test_unit(FS_SLKKey(kind == 0 ? "uaco" : "ewsp"), 100, 0);
        base->resources = 1510;
        T_ASSERT(S_MineOverlayBind(mine, base));
        G_InitSounds(mine);
        mine->sound->death = MOW_WORLD;
        worker->s.player = 1;
        worker->stand = unit_stand;
        if (kind == 0) {
            worker->data.UnitAbilities = &acolyte;
            worker->collision = 16;
            worker->unitinfo.MoveSpeed = 100;
            unit_stand(worker);
            T_ASSERT(S_AcolyteHarvestOrder(worker, mine));
            worker->currentmove->think(worker);
            T_ASSERT(S_AcolyteHarvestIsActive(worker));
        } else {
            cargo_t *cargo = G_AddCargo(mine);
            cargo->units[0] = worker;
            cargo->count = 1;
            worker->s.renderfx |= RF_HIDDEN;
            G_SetUnitFlag(worker, UNIT_FLAG_PAUSED, true);
        }

        unsigned const low = kind * 2;
        unsigned const collapse = low + 1;
        int32_t const gold_before = game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD];
        level.time = 1000;
        if (kind == 0) blight_mine_think(mine); else CAbilityEntangledGoldMine(mine, A_UPDATE, NULL);
        T_EQ(mine->resources, 1500u);
        T_EQ(mow_voices[1][low], 1u);
        T_EQ(mow_voices[0][low], 0u);
        level.time += 1000;
        if (kind == 0) blight_mine_think(mine); else CAbilityEntangledGoldMine(mine, A_UPDATE, NULL);
        T_EQ(mine->resources, 1490u);
        T_EQ(mow_voices[1][low], 1u);

        level.alliances[1][0] |= 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
        mine->resources = 1510;
        level.time += 1000;
        if (kind == 0) blight_mine_think(mine); else CAbilityEntangledGoldMine(mine, A_UPDATE, NULL);
        T_EQ(mine->resources, 1500u);
        T_EQ(mow_voices[1][low], 2u);
        T_EQ(mow_voices[0][low], 1u);

        mine->resources = 10;
        level.time += 1000;
        if (kind == 0) blight_mine_think(mine); else CAbilityEntangledGoldMine(mine, A_UPDATE, NULL);
        T_EQ(mine->resources, 0u);
        T_EQ(game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD] - gold_before, 40);
        T_EQ(mow_voices[1][low], 2u);
        T_EQ(mow_voices[1][collapse], 1u);
        T_EQ(mow_voices[0][collapse], 1u);
        /* The empty Haunted one falls apart, 50 of its 1200 life a second from its last gold on. */
        T_EQ(M_IsDead(mine), kind == 1);
        if (kind == 0) FOR_LOOP(i, 23) level.time += 1000, blight_mine_think(mine);
        T_EQ(mine->sound->world_pending, MOW_WORLD);
        T_ASSERT(M_IsDead(mine));
    }
    T_EQ(mow_bad_routing, 0u);
    G_SetSLKRows("AbilityData", old_abilities);
    G_SetSLKRows("UISounds", old_sounds);
    free_slk_rows(ability_rows);
    free_slk_rows(sound_rows);
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = theme;
    game_test_media = media;
}
#endif
