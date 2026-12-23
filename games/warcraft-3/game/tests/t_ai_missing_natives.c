#ifdef BZ_TESTS

/* The common.ai natives campaign AI scripts call that were not registered: SuicidePlayerUnits (h06x06.ai),
 * AttackMoveXY (u08x02.ai), GetBuilding and Unsummon (n07_rainbow.ai), CreepsOnMap (demo.ai) and the debug natives.
 * An unregistered native raises a runtime error and G_BotRunFrame then stops that player's whole AI, so every test
 * here drives the native from a player-bound AI script and checks the script is still running. */

#include "../g_local.h"
#include "jass/jass.h"
#include "../skills/s_skills.h"
#include "shared/test.h"

#define MN_FOOT MAKEFOURCC('h', 'f', 'o', 'o')
#define MN_AUNS MAKEFOURCC('A', 'u', 'n', 's')
#define MN_BOT 2 // player slot; the computer player every script here runs for
#define MN_FOE 1 // player slot; the player the waves are sent at
#define MN_STEPS 10 // frames; enough for a 270-speed unit to cover a distance no rounding explains

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Unsummon Building as the fixture authors it: no range (the caster walks up), a non-stock 80 damage per second. */
#define MN_UNSUMMON_SLK \
    "ID;PWXL;N;EBB;Y2;X8\n" \
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n" \
    "C;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\n" \
    "C;Y2;X1;K\"Auns\"\nC;Y2;X2;K\"Auns\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"structure,player\"\n" \
    "C;Y2;X5;K\"0\"\nC;Y2;X6;K\"0\"\nC;Y2;X7;K\"0.5\"\nC;Y2;X8;K\"80\"\nE\n"

static edict_t *mn_unit(uint32_t class_id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1000;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->unit_state->attack1.type = ATK_NORMAL;
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE;
    return unit;
}

static edict_t *mn_building(float x, float y, uint32_t player) {
    static UnitData_t const undead = { .race = STR_UNDEAD }; /* Unsummon Building takes no other race (#2837) */
    edict_t *bldg = mn_unit(MAKEFOURCC('u', 's', 'e', 'p'), x, y, player);
    bldg->data.UnitData = &undead;
    bldg->s.flags |= EF_BUILDING;
    bldg->movetype = MOVETYPE_NONE;
    bldg->targtype = TARG_STRUCTURE;
    return bldg;
}

/* Starts a script for the bot with its footmen in the attack captain and an optional staged point, then runs the
 * script to its Sleep. Starting a script clears the bot, so the stage can only be set in between. */
static bool mn_run(cstring_t script, vec2_t const *stage) {
    player_t *player = &game.clients[MN_BOT].ps;
    bot_t *bot = level.bots + MN_BOT;
    if (!G_BotStart(player, script, BOT_CAMPAIGN)) return false;
    G_BotCreateCaptains(player);
    G_BotInitAssault(player);
    G_BotAddAssault(player, 2, MN_FOOT);
    ARRAY_COUNT(bot->captains[BOT_CAPTAIN_ATTACK].strays) = 0; /* the captain has found them near by now */
    if (stage) G_BotSetStagePoint(player, stage->x, stage->y);
    G_BotRunFrame();
    return bot->vm && !jass_rterror_pending(bot->vm);
}

/* Whether the captain's AImove sent this unit to (x, y). Each member walks to its own place round that point. */
static bool mn_sent(edict_t const *unit, float x, float y) {
    vec2_t at;
    return G_GetCurrentOrderId(unit) == G_OrderId("AImove") && G_GetIssuedOrderPoint(unit, &at) &&
        Vector2_distance(&at, &MAKE(vec2_t, x, y)) < 0.01f;
}

TEST(wc3_ai_natives, every_registered_native_runs_to_the_next_sleep) {
    T_ASSERT(mn_run("test_missing_natives.ai", NULL));
}

/* common.ai's SuicideOnUnits is SuicideOnPlayer without the buildings: the wave goes for the player's units, with an
 * AImove to where the captain's target stands. */
TEST(wc3_ai_natives, suicide_player_units_attacks_units_and_passes_buildings) {
    botCaptain_t const *captain = level.bots[MN_BOT].captains + BOT_CAPTAIN_ATTACK;
    player_t *player = &game.clients[MN_BOT].ps;
    edict_t *first = mn_unit(MN_FOOT, 0, 0, MN_BOT), *second = mn_unit(MN_FOOT, 32, 0, MN_BOT);
    edict_t *hall = mn_building(128, 0, MN_FOE), *enemy = mn_unit(MN_FOOT, 512, 0, MN_FOE);
    vec2_t const stage = { 900, 0 };

    level.time = FRAMETIME; /* between two looks of the captain, which would take an enemy this near before the script runs */
    mn_unit(MN_FOOT, 2000, 2000, PLAYER_NEUTRAL_AGGRESSIVE); /* the script also asks CreepsOnMap */
    T_ASSERT(mn_run("test_suicide_player_units.ai", NULL));
    T_EQ(captain->state, BOT_CAPTAIN_ACTIVE);
    T_EQ(captain->target, enemy);
    T_FEQ(captain->goal.x, enemy->s.origin2.x, 0.001f);
    T_ASSERT(mn_sent(first, enemy->s.origin2.x, enemy->s.origin2.y));
    T_ASSERT(mn_sent(second, enemy->s.origin2.x, enemy->s.origin2.y));

    /* The building is the nearer target, and SuicidePlayer, which takes buildings too, picks it. */
    T_ASSERT(G_BotSuicidePlayer(player, MN_FOE, false));
    T_EQ(captain->target, hall);
    T_ASSERT(mn_sent(first, hall->s.origin2.x, hall->s.origin2.y));

    /* With no unit left the wave goes to the staged point rather than at the building. */
    enemy->health.value = 0;
    T_ASSERT(mn_run("test_suicide_player_units.ai", &stage));
    T_NULL(captain->target);
    T_NOT_NULL(first->goalentity);
    T_ASSERT(first->goalentity != hall);
    T_ASSERT(mn_sent(first, stage.x, stage.y));
}

/* u08x02.ai's attack_move: the group leaves for the point, and CaptainAtGoal has a goal to measure against. */
TEST(wc3_ai_natives, attack_move_xy_sends_the_attack_captain_to_the_point) {
    botCaptain_t *captain = level.bots[MN_BOT].captains + BOT_CAPTAIN_ATTACK;
    vec2_t const point = { 512, 256 };
    edict_t *first = mn_unit(MN_FOOT, 0, 0, MN_BOT), *second = mn_unit(MN_FOOT, 32, 0, MN_BOT);
    float const far1 = Vector2_distance(&first->s.origin2, &point), far2 = Vector2_distance(&second->s.origin2, &point);

    T_ASSERT(mn_run("test_attack_move_xy.ai", NULL));
    T_EQ(captain->state, BOT_CAPTAIN_ACTIVE);
    T_FEQ(captain->goal.x, point.x, 0.001f);
    T_FEQ(captain->goal.y, point.y, 0.001f);
    T_ASSERT(mn_sent(first, point.x, point.y));
    T_ASSERT(mn_sent(second, point.x, point.y));
    T_ASSERT(!G_BotCaptainAtGoal(&game.clients[MN_BOT].ps));

    FOR_LOOP(i, MN_STEPS) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    T_ASSERT(Vector2_distance(&first->s.origin2, &point) < far1 - 100.0f);
    T_ASSERT(Vector2_distance(&second->s.origin2, &point) < far2 - 100.0f);
}

/* 1.29.2's AttackMoveXY calls a retreating captain and its group back, as CaptainAttack and AttackMoveKill do. */
TEST(wc3_ai_natives, attack_move_xy_turns_a_retreating_captain_round) {
    player_t *player = &game.clients[MN_BOT].ps;
    botCaptain_t *captain = level.bots[MN_BOT].captains + BOT_CAPTAIN_ATTACK;
    edict_t *unit = mn_unit(MN_FOOT, 0, 0, MN_BOT);

    T_ASSERT(G_BotStart(player, "test_attack_move_xy.ai", BOT_CAMPAIGN));
    G_BotCreateCaptains(player);
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 1, MN_FOOT));
    G_BotSetCaptainHome(player, 1, 4000, 4000); /* far from the captain, or its retreat ends as arrived this frame */
    captain->state = BOT_CAPTAIN_RETREATING;
    G_BotRunFrame();
    T_NOT_NULL(level.bots[MN_BOT].vm);
    T_ASSERT(!jass_rterror_pending(level.bots[MN_BOT].vm));
    T_EQ(captain->state, BOT_CAPTAIN_ACTIVE);
    T_ASSERT(mn_sent(unit, 512, 256));
    T_ASSERT(Vector2_distance(&captain->goal, &MAKE(vec2_t, 512, 256)) < 1.0f);
}

/* common.ai's UnsummonAll (n07_rainbow.ai): one building after another until GetBuilding has none to give. */
TEST(wc3_ai_natives, unsummon_all_loop_unsummons_every_building_and_ends) {
    slkTestData_t *rows = parse_slk_string(MN_UNSUMMON_SLK), *old = G_SetSLKRows("AbilityData", rows);
    bot_t *bot = level.bots + MN_BOT;
    edict_t *acolyte = mn_unit(MAKEFOURCC('u', 'a', 'c', 'o'), 48, 0, MN_BOT);
    edict_t *first = mn_building(64, 0, MN_BOT), *second = mn_building(160, 0, MN_BOT);
    edict_t *foreign = mn_building(64, 64, MN_FOE);

    level.time = 1000;
    acolyte->unit_state->ranks[0] = MAKE(heroability_t, .code = MN_AUNS, .level = 1);
    first->health.value = first->health.max_value = second->health.value = second->health.max_value = 100;
    T_ASSERT(mn_run("test_unsummon_all.ai", NULL));
    T_ASSERT(G_BuildingIsUnsummoning(first)); /* the acolyte stands beside it */
    T_ASSERT(!G_BuildingIsUnsummoning(second));
    T_ASSERT(!bot->stage_valid);

    /* The script asks again every two seconds; the acolyte walks to the second building while the first comes down. */
    FOR_LOOP(i, 200) {
        if (bot->stage_valid) break;
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        G_BotRunFrame();
    }
    T_NOT_NULL(bot->vm);
    T_ASSERT(!jass_rterror_pending(bot->vm));
    T_ASSERT(bot->stage_valid); /* the loop ended: GetBuilding answered null */
    T_ASSERT(M_IsDead(first));
    T_ASSERT(G_BuildingIsUnsummoning(second) || M_IsDead(second));
    T_ASSERT(!G_BuildingIsUnsummoning(foreign)); /* another player's building is not this player's to give */
    T_FEQ(foreign->health.value, 1000, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
