#ifdef BZ_TESTS
#include "t_step_rows.h"

/* #1372. The same Footman hits twice on the walk home. Its second hit steps the
 * walker back across the next gathering tick, unless a map replaces the step. */
static void hsa_answer(bool replace, bool second) {
    static umove_t chase = { "attack", NULL, NULL, CAbilityAttack };
    setup_test_world();
    level.time = 3500;
    bot_t *bot = &level.bots[2];
    T_ASSERT(G_BotStart(&game.clients[2].ps, "test_idle.ai", BOT_MELEE));
    bot->flags |= BOT_UNITS_FLEE;
    game.clients[2].jass.controller = 1;
    G_SetPlayerAlliance(bot->player, &game.clients[1].ps, ALLIANCE_PASSIVE, false);
    edict_t *unit = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 500, 0);
    edict_t *foe = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 440, 0);
    unit->s.player = 2;
    foe->s.player = 1;
    step_rows(unit, false);
    step_rows(foe, false);
    foe->goalentity = unit;
    foe->currentmove = &chase;
    if (second) {
        edict_t *other = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 400, 0);
        other->s.player = 1;
        other->goalentity = unit;
        other->currentmove = &chase;
    }
    bot->homing = gi.MemAlloc(sizeof(*bot->homing));
    ARRAY_COUNT(bot->homing) = 1;
    *bot->homing = MAKE(botHoming_t, .unit = unit, .spawn_time = unit->spawn_time,
                        .state = BOT_HOMING_FIGHT, .foe = foe, .foe_born = foe->spawn_time);
    unit->health.value = 409;
    T_DamageEx(unit, foe, 10, true);
    vec2_t point;
    T_ASSERT(G_GetIssuedOrderPoint(unit, &point));
    T_FEQ(point.x, 690, 0.01f);
    if (replace) T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 900, 0)));
    unit->s.origin2.x += 94;
    foe->s.origin2.x += 20;
    level.time = 4000 - FRAMETIME;
    G_BotGatherHome(bot);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    level.time += FRAMETIME;
    G_BotGatherHome(bot);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId(replace || second ? "move" : "attack"));
    T_ASSERT(G_GetIssuedOrderPoint(unit, &point));
    T_FEQ(point.x, replace ? 900 : second ? 690 : 460, 0.01f);
    G_BotStop(2);
}

TEST(wc3_home_step, answers_the_attacker_on_the_next_tick) { hsa_answer(false, false); }
TEST(wc3_home_step, leaves_a_script_move_alone) { hsa_answer(true, false); }
TEST(wc3_home_step, does_not_guess_between_attackers) { hsa_answer(false, true); }
#endif
