#ifdef BZ_TESTS
/*
 * t_ally_color_world.c — Ally Color Mode in the world (mode 2) recolours units and buildings for the viewer that
 * chose it (#785). Measured 2026-12-13 in 1.29.2
 * (docs/games/warcraft-3/team-colors.md#ally-color-mode-in-the-world): the viewer's own units blue (MiscData TeamColorFilter ColorIndexPlayer), even one recoloured by SetUnitColor; teal
 * (ColorIndexAlly) for an owner the viewer is passive toward, whatever the owner's alliance back; red
 * (ColorIndexEnemy) for the rest; Neutral Hostile maroon (ColorIndexCreep); Neutral Passive kept its colour.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define ACW_RETAIL "[TeamColorFilter]\nColorIndexPlayer=1\nColorIndexAlly=2\nColorIndexCreep=12\nColorIndexEnemy=0\n"
#define ACW_PLAYERS 4 // players; the viewer 0, 1 it is passive toward, 2 passive toward it only, 3 an enemy
#define ACW_GREEN 6 // team colour index; the viewer's own, none of the filter's

static stbIniCache_t acw_saved_misc;

/* A unit of `player` in `color`, as the snapshot carries it. */
static edict_t *ACW_Unit(uint32_t player, uint32_t color, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 512.0f);
    ent->s.player = player, ent->svflags |= SVF_MONSTER;
    G_SetUnitTeamColor(ent, color);
    return ent;
}

/* The team colour `viewer`'s snapshot draws `ent` in. */
static uint32_t ACW_Seen(uint32_t viewer, edict_t const *ent) {
    entityState_t state = ent->s;
    globals.CustomizeEntity(viewer, ent, &state);
    return ((state.effect_flags & EFX_TEAM_COLOR_MASK) >> EFX_TEAM_COLOR_SHIFT) - 1u;
}

static void ACW_Seat(void) {
    reset_entities(); setup_test_world();
    acw_saved_misc = game.config.misc, game.config.misc = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, ACW_RETAIL));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, ACW_PLAYERS) {
        game.clients[i].ps.number = i, game.clients[i].ps.color = i ? 3 + i : ACW_GREEN;
        game.clients[i].ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = WC3_MINIMAP_ALLY_COLOR_PLAYERS;
    }
    level.alliances[0][1] = level.alliances[2][0] = 1u << ALLIANCE_PASSIVE;
}

static void ACW_End(void) {
    Stb_IniCacheFree(&game.config.misc), game.config.misc = acw_saved_misc;
    FOR_LOOP(i, ACW_PLAYERS) game.clients[i].ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
}

TEST(wc3_ally_color_world, world_mode_draws_units_as_self_ally_enemy_or_creep) {
    edict_t *own, *tinted, *ally, *they_pass, *enemy, *creep, *passive;

    ACW_Seat();
    own = ACW_Unit(0, ACW_GREEN, 0.0f);
    tinted = ACW_Unit(0, 3, 100.0f); /* SetUnitColor(PLAYER_COLOR_PURPLE) */
    ally = ACW_Unit(1, 4, 200.0f);
    they_pass = ACW_Unit(2, 5, 300.0f);
    enemy = ACW_Unit(3, 6, 400.0f);
    creep = ACW_Unit(PLAYER_NEUTRAL_AGGRESSIVE, 20, 500.0f);
    passive = ACW_Unit(PLAYER_NEUTRAL_PASSIVE, 21, 600.0f);
    /* Player colours and the minimap-only mode draw every unit in its own colour. */
    G_SetMinimapAllyColor(&game.clients[0], WC3_MINIMAP_ALLY_COLOR_MINIMAP);
    T_EQ(ACW_Seen(0, own), ACW_GREEN);
    T_EQ(ACW_Seen(0, ally), 4);
    T_EQ(ACW_Seen(0, enemy), 6);
    G_SetMinimapAllyColor(&game.clients[0], WC3_MINIMAP_ALLY_COLOR_WORLD);
    T_EQ(ACW_Seen(0, own), 1);
    T_EQ(ACW_Seen(0, tinted), 1);
    T_EQ(ACW_Seen(0, ally), 2);
    T_EQ(ACW_Seen(0, they_pass), 0);
    T_EQ(ACW_Seen(0, enemy), 0);
    T_EQ(ACW_Seen(0, creep), 12);
    T_EQ(ACW_Seen(0, passive), 21);
    /* Each viewer's own choice: player 1 keeps player colours and sees the viewer's units green. */
    T_EQ(ACW_Seen(1, own), ACW_GREEN);
    T_EQ(G_GetUnitTeamColor(own), ACW_GREEN);
    ACW_End();
}

#endif
