#ifndef T_ENEMY_FIXTURE_H
#define T_ENEMY_FIXTURE_H
#ifdef BZ_TESTS

/* A computer with its Town Hall on the captains' open world (t_captain_fixture.h), and what others own there: buildings,
 * Gold Mines, workers, Heroes and Footmen. t_bot_enemy.c asks who its enemies are, t_bot_expansion.c which mine is next. */
#include "t_captain_fixture.h"
#include "../ai/bot_enemy.h"

enum {
    BEN_HALL = MAKEFOURCC('h','t','o','w'),
    BEN_FARM = MAKEFOURCC('h','h','o','u'),
    BEN_TOWER = MAKEFOURCC('h','g','t','w'),
    BEN_MINE = MAKEFOURCC('n','g','o','l'),
    BEN_PEASANT = MAKEFOURCC('h','p','e','a'),
    BEN_PALADIN = MAKEFOURCC('H','p','a','l'),
    BEN_THIRD = 3, // player slot; one more enemy, at peace with CAPT_FOE, or an ally
    BEN_HOME = -1600, // world x of the computer's Town Hall, which stands on the x axis
};

/* 1.29.2's rows cut to what the answers read: who is a building, a town hall or a worker, and everyone's level. */
static const char ben_balance_slk[] =
    "ID;PWXL;N;E\nB;X4;Y8;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"level\"\nC;X3;K\"isbldg\"\nC;X4;K\"type\"\n"
    "C;X1;Y2;K\"htow\"\nC;X3;K1\nC;X4;K\"TownHall,Mechanical\"\n"
    "C;X1;Y3;K\"hhou\"\nC;X3;K1\nC;X4;K\"Mechanical\"\n"
    "C;X1;Y4;K\"hgtw\"\nC;X2;K1\nC;X3;K1\nC;X4;K\"Mechanical\"\n"
    "C;X1;Y5;K\"hfoo\"\nC;X2;K2\n"
    "C;X1;Y6;K\"hpea\"\nC;X2;K1\nC;X4;K\"Peon\"\n"
    "C;X1;Y7;K\"Hpal\"\nC;X2;K5\n"
    "C;X1;Y8;K\"ngol\"\nC;X3;K1\nE\n";
static UnitAbilities_t const ben_mine_abilities = { .abilList = "Agld" };
static slkTestData_t *ben_rows, *ben_old;

/* Anything but a Footman, who comes from capt_unit: it stands where it is. */
static inline edict_t *ben_unit(uint32_t id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = CAPT_LIFE;
    unit->stand = unit_stand;
    if (id == BEN_TOWER) unit->unit_state->attack1.type = ATK_PIERCE;
    if (id == BEN_PALADIN) unit->unit_state->hero.level = 1;
    gi.LinkEntity(unit);
    return unit;
}

static inline edict_t *ben_mine(float x, float y, int32_t gold) {
    edict_t *mine = ben_unit(BEN_MINE, x, y, PLAYER_NEUTRAL_PASSIVE);
    mine->data.UnitAbilities = &ben_mine_abilities;
    mine->resources = gold;
    G_SetUnitFlag(mine, UNIT_FLAG_INVULNERABLE, true); /* as the game makes every Gold Mine */
    return mine;
}

/* The computer with its captains and its Town Hall in an open world of 4096 units a side, and nobody else there. */
static inline player_t *ben_begin(void) {
    ben_rows = parse_slk_string(ben_balance_slk);
    ben_old = G_SetSLKRows("UnitBalance", ben_rows);
    player_t *player = capt_camp(0), *foe = &game.clients[CAPT_FOE].ps, *third = &game.clients[BEN_THIRD].ps;
    third->number = BEN_THIRD;
    G_SetPlayerAlliance(foe, third, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(third, foe, ALLIANCE_PASSIVE, true);
    ben_unit(BEN_HALL, BEN_HOME, 0, CAPT_BOT);
    return player;
}

static inline void ben_end(void) {
    G_BotStop(CAPT_BOT);
    reset_entities();
    G_SetSLKRows("UnitBalance", ben_old);
    free_slk_rows(ben_rows);
}

#endif
#endif
