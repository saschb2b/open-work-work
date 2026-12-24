#ifndef T_HOME_ARMY_FIXTURE_H
#define T_HOME_ARMY_FIXTURE_H
#ifdef BZ_TESTS

/* A computer whose script began as common.ai's do, StopGathering and CreateCaptains, with the army its defence captain
 * leads at home: t_home_army.c, t_home_army_gather.c, and with a player it is allied with t_bot_ally_defend.c and
 * t_ally_defend_callbacks.c. */
#include "t_captain_fixture.h"
#include "../ai/bot_release.h"
#include "../ai/bot_threat.h"

#define HOM_MADE 100 // ms of game time at which the captains are made: a script's looks at its threat fall on x.1 s
#define HOM_REST 4000 // ms; by then the new army has been gathered and stands at its home
#define HOM_FAR 1500.0f // world units from the home to an enemy no unit there takes by itself
#define HOM_ALLY 3 // player slot; a player the computer comes to the help of, no computer itself

static inline botCaptain_t *hom_guards(void) { return level.bots[CAPT_BOT].captains + BOT_CAPTAIN_DEFENSE; }
static inline botCaptain_t *hom_wave(void) { return level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK; }

static inline edict_t *hom_building(uint32_t class_id, uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->s.flags |= EF_BUILDING;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1500;
    unit->stand = unit_stand; unit->die = unit_die;
    unit->targtype = TARG_STRUCTURE;
    gi.LinkEntity(unit);
    return unit;
}

/* A Footman of the computer's that comes into play while its script runs. */
static inline edict_t *hom_made(float x, float y) {
    edict_t *unit = capt_unit(x, y, CAPT_BOT);
    G_BotUnitReady(unit);
    return unit;
}

/* The computer's Town Hall, beside its home at (CAPT_BASE, 0). */
static inline edict_t *hom_hall(void) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','t','o','w') && ent->s.player == CAPT_BOT) return ent;
    return NULL;
}

/* An empty world but for that hall, with the captains made `made` ms into the game. */
static inline player_t *hom_begin(uint32_t made, bool melee) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    reset_entities();
    setup_test_world();
    capt_world(NULL);
    level.time = made;
    ((mapInfo_t *)level.mapinfo)->players[CAPT_BOT].playerType = kPlayerTypeComputer;
    game.clients[CAPT_BOT].jass.controller = 1;
    player->number = CAPT_BOT;
    game.clients[CAPT_FOE].ps.number = CAPT_FOE;
    G_SetPlayerAlliance(player, &game.clients[CAPT_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[CAPT_FOE].ps, player, ALLIANCE_PASSIVE, false);
    hom_building(MAKEFOURCC('h','t','o','w'), CAPT_BOT, CAPT_BASE - 300, 0);
    T_ASSERT(G_BotStart(player, "test_idle.ai", melee ? BOT_MELEE : BOT_CAMPAIGN));
    level.bots[CAPT_BOT].threat.melee = melee;
    G_BotStopGathering(player);
    G_BotCreateCaptains(player);
    G_BotSetCaptainHome(player, 3, CAPT_BASE, 0);
    G_BotTeleportCaptain(player, CAPT_BASE, 0);
    return player;
}

/* The same with `count` Footmen made at the home since, at rest there. */
static inline player_t *hom_world(int count, bool melee) {
    player_t *player = hom_begin(HOM_MADE, melee);
    FOR_LOOP(i, count) hom_made(CAPT_BASE - 40.0f * (i % 2), 40.0f * (i / 2));
    capt_run(HOM_REST - HOM_MADE);
    return player;
}

/* HOM_ALLY and the computer are allied and help each other, as bj_ALLIANCE_ALLIED has it, or no longer. */
static inline void hom_ally(bool allied) {
    static PLAYERALLIANCE const kinds[] = { ALLIANCE_PASSIVE, ALLIANCE_HELP_REQUEST, ALLIANCE_HELP_RESPONSE };
    player_t *player = &game.clients[CAPT_BOT].ps, *ally = &game.clients[HOM_ALLY].ps;
    ally->number = HOM_ALLY;
    FOR_LOOP(i, sizeof(kinds) / sizeof(*kinds)) {
        G_SetPlayerAlliance(player, ally, kinds[i], allied);
        G_SetPlayerAlliance(ally, player, kinds[i], allied);
    }
}

/* A creep that stands where it is and strikes nobody, as the probes' paused ones. */
static inline edict_t *hom_creep(float x, float y) {
    edict_t *creep = capt_idler(x, y);
    creep->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    return creep;
}

/* What a Ghoul and a Peasant gather wood with, as 1.29.2 has it. */
static char const hom_wood_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"Dur1\"\n"
    "C;Y2;X1;K\"Ahrl\"\nC;Y2;X2;K\"Ahrl\"\nC;Y2;X3;K116\nC;Y2;X4;K2\nC;Y2;X5;K20\nC;Y2;X6;K1.35\n"
    "C;Y3;X1;K\"Ahar\"\nC;Y3;X2;K\"Ahar\"\nC;Y3;X3;K116\nC;Y3;X4;K1\nC;Y3;X5;K10\nC;Y3;X6;K1.1\nE\n";

void SP_monster_tree(edict_t *self);

/* A tree for the town to gather at, if it is not over 1200 from its hall. */
static inline edict_t *hom_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    return tree;
}

static inline void hom_done(void) {
    hom_ally(false);
    G_BotStop(CAPT_BOT);
    game.clients[CAPT_BOT].jass.controller = 0;
    reset_entities();
}

/* A script removes everybody at home, as after a lost fight. Each leaves the captain in that instant. */
static inline void hom_remove_all(void) {
    for (uint32_t i = ARRAY_COUNT(hom_guards()->units); i-- > 0;) G_DeferScriptUnitRemoval(hom_guards()->units[i]);
    T_ASSERT(IS_ARRAY_EMPTY(hom_guards()->units));
}

/* Whether everybody in the home army got this order last, at this point. */
static inline bool hom_all(cstring_t order, float x, float y) {
    bool all = !IS_ARRAY_EMPTY(hom_guards()->units);
    FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units) all &= capt_issued(*member, order, x, y);
    return all;
}

/* Whether these are the orders `unit` got since queue index `from`. */
static inline bool hom_got(edict_t const *unit, uint32_t from, cstring_t want) {
    bool const same = !strcmp(capt_orders(unit, from), want);
    if (!same) fprintf(stderr, "one at home got [%s], wanted [%s]\n", capt_orders(unit, from), want);
    return same;
}

#endif
#endif
