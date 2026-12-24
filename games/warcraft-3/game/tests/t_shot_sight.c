#ifdef BZ_TESTS
#include "t_utils.h"

/* A shot from beyond sight reveals its launch tile before impact (#2317). */
TEST(wc3_shot_sight, a_missile_lights_the_ground_for_the_target) {
    vec2_t const shot = { 576, 778 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    G_FowInit();
    FOR_LOOP(p, 3) G_FowConnectPlayer(p);
    edict_t *giant = make_combat_unit(MAKEFOURCC('e','m','t','g'), 1600, 576, 288);
    edict_t *archer = make_combat_unit(MAKEFOURCC('e','a','r','c'), 240, shot.x, shot.y);
    giant->s.player = 0;
    archer->s.player = 1;
    giant->targtype = archer->targtype = TARG_GROUND;
    giant->runtime.sight_radius.day = giant->runtime.sight_radius.night = 128;
    archer->runtime.sight_radius.day = archer->runtime.sight_radius.night = 900;
    archer->think = monster_think;
    archer->movetype = MOVETYPE_STEP;
    archer->s.angle = archer->facing = -M_PI / 2;
    archer->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE,
        .range = 600, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .damagePoint = 0.3f,
        .cooldown = 1.5f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 900);
    gi.LinkEntity(giant);
    gi.LinkEntity(archer);
    G_FowUpdate();
    T_ASSERT(G_FowPointState(0, &shot) != WC3_FOG_STATE_VISIBLE);
    T_ASSERT(unit_issuetargetorder(archer, "attack", giant));
    FOR_LOOP(i, 10) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_FowUpdate();
        if (G_FowPointState(0, &shot) == WC3_FOG_STATE_VISIBLE) break;
    }
    T_EQ(G_FowPointState(0, &shot), WC3_FOG_STATE_VISIBLE);
    T_EQ(G_FowPointState(0, &(vec2_t){448, 650}), WC3_FOG_STATE_VISIBLE);
    T_ASSERT(G_FowPointState(0, &(vec2_t){704, 778}) != WC3_FOG_STATE_VISIBLE);
    T_ASSERT(G_FowPointState(2, &shot) != WC3_FOG_STATE_VISIBLE);
    T_ASSERT(!S_UnitIsDetectedByPlayer(archer, 0));
    T_FEQ(giant->health.value, 1600, 0.01f);
    G_FreeEdict(archer);
    level.time += 2000;
    G_RunEntities();
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &shot), WC3_FOG_STATE_VISIBLE);
    level.time += 1100;
    G_RunEntities();
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &shot), WC3_FOG_STATE_FOGGED);
    G_FowShutdown();
    reset_entities();
}
TEST(wc3_shot_sight, a_map_can_widen_the_flash_and_shared_vision_inherits_it) {
    stbIniCache_t const saved = game.config.misc;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_FowInit();
    FOR_LOOP(p, 3) G_FowConnectPlayer(p);
    uint32_t const alliance = level.alliances[0][2];
    level.alliances[0][2] |= 1u << ALLIANCE_SHARED_VISION;
    game.config.misc = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, "[Misc]\nFoggedAttackRevealRadius=512\nFogFlashTime=1\n"));
    edict_t *target = make_combat_unit(MAKEFOURCC('e','m','t','g'), 1600, 576, 288);
    edict_t *archer = make_combat_unit(MAKEFOURCC('e','a','r','c'), 240, 576, 778);
    target->s.player = 0;
    archer->s.player = 1;
    vec2_t const east = { 960, 778 };
    S_RevealShot(archer, target);
    T_EQ(G_FowPointState(0, &east), WC3_FOG_STATE_VISIBLE);
    T_EQ(G_FowPointState(2, &east), WC3_FOG_STATE_VISIBLE);
    uint32_t const count = globals.num_edicts;
    S_RevealShot(archer, target);
    T_EQ(globals.num_edicts, count);
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = saved;
    level.alliances[0][2] = alliance;
    G_FowShutdown();
    reset_entities();
}

/* The killed still see for their type's death time (dead-sight.j, #3185): a Footman 3.04 s, a Far Seer, a Hero, 2.1. */
TEST(wc3_shot_sight, the_dying_see_until_their_death_is_over) {
    static UnitData_t const deaths = { .id = MAKEFOURCC('h','f','o','o'), .death = 1.0f, .deathType = 3 };
    vec2_t const near = { 700, 288 };
    FOR_LOOP(hero, 2) {
        reset_entities();
        setup_test_world();
        level.time = 1000;
        memset(level.alliances, 0, sizeof(level.alliances));
        G_FowInit();
        FOR_LOOP(p, 2) G_FowConnectPlayer(p);
        edict_t *unit = hero ? make_hero(MAKEFOURCC('H','p','a','l'), 420, 100, 576, 288)
                             : make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 576, 288);
        unit->s.player = 0;
        unit->data.UnitData = &deaths;
        unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = 400;
        T_EQ(G_UnitIsHero(unit), hero);
        unit_die(unit, NULL);
        level.time += 900;
        G_FowUpdate();
        T_EQ(G_FowPointState(0, &near), WC3_FOG_STATE_VISIBLE);
        T_ASSERT(G_FowPointState(1, &near) != WC3_FOG_STATE_VISIBLE);
        level.time += 100;
        G_FowUpdate();
        T_EQ(G_FowPointState(0, &near), WC3_FOG_STATE_FOGGED);
        G_FowShutdown();
    }
    reset_entities();
}
#endif
