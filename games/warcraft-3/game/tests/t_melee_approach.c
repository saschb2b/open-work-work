#ifdef BZ_TESTS
#include "t_utils.h"
#include <string.h>

/* Use the fixture Paladin with the Blademaster's reach and speed from hero-approach.j.
 * Put the line one cell farther out so neither route can swing before meeting a blocker.
 * The paused blockers keep an attack walk, as in the trace after their neighbour took a hit. */
static void approach_play(bool point, bool blocked) {
    static uint8_t cells[128 * 128];
    edict_t *hero = NULL, *target = NULL;
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells));
    CM_SetupTestPathmap(128, 128, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-2048, -2048}, .max = {2048, 2048}));
    gi.ClearWorld();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(
        "globals\n unit a\n unit t\nendglobals\n"
        "function main takes nothing returns nothing\n"
        " set t = CreateUnit(Player(1), 'Hpal', -4., 0., 180.)\n"
        " call PauseUnit(t,true)\n"
        " set a = CreateUnit(Player(0), 'Hpal', -504., -130., 0.)\n"
        "endfunction\n"
        "function blocker takes real y returns nothing\n"
        " local unit u = CreateUnit(Player(0),'hfoo',-116.,y,0.)\n"
        " call IssueTargetOrder(u,\"attack\",t)\n"
        " call PauseUnit(u,true)\n"
        "endfunction\n"
        "function line takes nothing returns nothing\n"
        " call blocker(-70.)\n call blocker(0.)\n call blocker(70.)\n"
        "endfunction\n"
        "function direct takes nothing returns nothing\n"
        " call IssueTargetOrder(a,\"attack\",t)\nendfunction\n"
        "function march takes nothing returns nothing\n"
        " call IssuePointOrder(a,\"attack\",496.,80.)\nendfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *u = &g_edicts[i];
        if (!u->inuse) continue;
        if (u->class_id == MAKEFOURCC('H','p','a','l') && !u->s.player) hero = u;
        else if (u->class_id == MAKEFOURCC('H','p','a','l')) target = u;
    }
    T_ASSERT(hero && target);
    if (!hero || !target) return;
    hero->collision = target->collision = 32;
    target->health.value = target->health.max_value = 500;
    target->targtype = TARG_GROUND;
    hero->unitinfo.MoveSpeed = 320;
    hero->unitinfo.TurnSpeed = 0.6f;
    hero->unitinfo.PropWindow = 1.0472f;
    hero->runtime.acquisition_range = hero->unitinfo.AcquireRange = 500;
    hero->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    hero->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_HERO, .weapon = WPN_NORMAL, .damageBase = 20,
        .numberOfDice = 1, .sidesPerDie = 2, .damagePoint = 0.33f, .backswingPoint = 0.5f, .cooldown = 1.77f,
        .range = 100, .rangeBuffer = 250, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    jass_callbyname(level.vm, point ? "march" : "direct", false);
    level.started = level.scriptsStarted = true;
    FOR_LOOP(tick, 60) {
        if (blocked && tick == 7) {
            jass_callbyname(level.vm, "line", false);
            FOR_LOOP(i, globals.num_edicts) {
                edict_t *u = &g_edicts[i];
                if (!u->inuse || u->class_id != MAKEFOURCC('h','f','o','o')) continue;
                u->collision = 31;
                gi.LinkEntity(u);
                T_ASSERT(G_UnitHasFlag(u, UNIT_FLAG_PAUSED));
                T_ASSERT(u->currentmove && u->currentmove->travel);
            }
        }
        level.time += FRAMETIME;
        globals.RunFrame();
        if (target->health.value < 500) break;
    }
    T_ASSERT(target->health.value < 500);
    T_ASSERT(Vector2_distance(&hero->s.origin2, &target->s.origin2) <= 164.0f);
}

TEST(wc3_melee_approach, stationary_hero_in_the_open) {
    approach_play(false, false);
    approach_play(true, false);
}

TEST(wc3_melee_approach, stationary_hero_behind_three_friendly_footmen) {
    approach_play(false, true);
    approach_play(true, true);
}
#endif
