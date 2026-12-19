#ifdef BZ_TESTS
/*
 * t_artillery_flight.c — 1.29.2 artillery/aline flight timing, no-lead aiming,
 * tower/artillery windup range buffer, and tower retargeting on range/minRange exit (#2816).
 */
#include "t_utils.h"

typedef struct {
    float reaction_delay;
} artfSaved_t;

static void artf_begin(artfSaved_t *saved) {
    saved->reaction_delay = game.constants.reactionDelay;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    game.constants.reactionDelay = 0.0f;
}

static void artf_end(artfSaved_t const *saved) {
    game.constants.reactionDelay = saved->reaction_delay;
    reset_entities();
}

static edict_t *artf_unit(int player, uint32_t id, float x, float y, float hp, float col, float speed) {
    edict_t *u = make_combat_unit(id, hp, x, y);
    u->s.player = player;
    u->s.origin.z = CM_GetHeightAtPoint(x, y);
    u->think = monster_think;
    u->collision = col;
    u->targtype = TARG_GROUND;
    u->unitinfo.MoveSpeed = speed;
    u->unit_state->defense_type = 7; /* Unarmored */
    u->unit_state->armor_value = 0.0f;
    u->unit_state->attack1.type = ATK_NONE;
    u->unit_state->attack2.type = ATK_NONE;
    gi.LinkEntity(u);
    return u;
}

static edict_t *artf_tower(float x, float y, UnitWeapons_t const *weapons, UnitProfile_t const *profile,
                           unitAttack_t const *atk, float acquire) {
    edict_t *t = make_combat_unit(MAKEFOURCC('h','b','a','r'), 500, x, y);
    t->s.player = 0;
    t->s.origin.z = CM_GetHeightAtPoint(x, y);
    t->think = monster_think;
    t->aiflags |= AI_IMMOBILE;
    t->collision = 64.0f;
    t->runtime.acquisition_range = acquire;
    t->data.UnitWeapons = weapons;
    t->data.UnitProfile = profile;
    t->unit_state->attack1 = *atk;
    t->unit_state->attack2.type = ATK_NONE;
    gi.LinkEntity(t);
    return t;
}

static void artf_step_frames(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
}

/* Measure launch-to-impact milliseconds for a fixed-target attack shot, regardless of edict slot order. */
static int32_t artf_stationary_flight(weaponType_t weapon, float launch_z, float speed, float dist,
                                      bool lower_slot, bool attack_ground) {
    artfSaved_t saved;
    UnitWeapons_t weapons = {
        .attacksEnabled = 1, .acquisitionRange = 1200,
        .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND },
    };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','c','t','w'), .attack[0] = { .speed = speed, .homing = false } };
    unitAttack_t atk = {
        .type = ATK_CHAOS, .weapon = weapon, .damageBase = 100, .range = 1200, .rangeBuffer = 250,
        .cooldown = 5.0f, .damagePoint = 0.3f, .backswingPoint = 0.3f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .origin = { 0, 0, launch_z },
        .projectile = { .speed = speed }, .areaFull = 50, .areaMedium = 100, .areaSmall = 125,
        .factorMedium = 0.5f, .factorSmall = 0.1f,
    };
    artf_begin(&saved);
    edict_t *slot_holder = lower_slot ? G_Spawn() : NULL;
    edict_t *tower = artf_tower(0, 0, &weapons, &profile, &atk, 1200);
    edict_t *target = artf_unit(1, BZ_WC3_UNIT_FOOTMAN, 0, dist, 500, 16, 0);
    G_SetUnitFlag(target, UNIT_FLAG_PAUSED, true);
    if (slot_holder) G_FreeEdict(slot_holder); /* rocket reuses a lower slot than the tower */
    if (attack_ground) {
        vec2_t pt = { 0, dist };
        T_ASSERT(S_OrderAttackGround(tower, &pt));
    } else {
        T_ASSERT(S_OrderAttack(tower, target));
    }
    uint32_t launch_time = 0;
    int32_t flight = -1;
    FOR_LOOP(i, 30) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
        if (!launch_time) {
            FILTER_EDICTS(e, e->inuse && e->owner == tower && e->movetype == MOVETYPE_FLYMISSILE) {
                launch_time = level.time;
                break;
            }
        }
        if (target->health.value < 500.0f) {
            flight = launch_time ? (int32_t)(level.time - launch_time) : 0;
            break;
        }
    }
    artf_end(&saved);
    return flight;
}

/* 1.29.2 artillery/aline fly exact 2D planar distance / Missilespeed (ignoring launchZ=160 and arc)
 * and start stepping at release regardless of edict slot order. */
TEST(wc3_artillery_flight, planar_distance_ignores_launch_height_and_steps_at_release) {
    /* hctw: launchZ=160, speed=700 (70/frame). d2d=128 takes 2 steps (100ms after launch frame),
     * while 3D sqrt(128^2+160^2)=204.9 took 3 steps, plus an extra frame on lower edict slots. */
    T_EQ(artf_stationary_flight(WPN_ARTILLERY, 160.0f, 700.0f, 128.0f, false, false), 100);
    T_EQ(artf_stationary_flight(WPN_ARTILLERY, 160.0f, 700.0f, 128.0f, true, false), 100);
    /* d2d=250 -> 4 steps (300ms after launch frame); 3D=296.8 took 5 steps. */
    T_EQ(artf_stationary_flight(WPN_ARTILLERY, 160.0f, 700.0f, 250.0f, false, false), 300);
    T_EQ(artf_stationary_flight(WPN_ARTILLERY, 160.0f, 700.0f, 250.0f, true, false), 300);
    /* Attack Ground uses the exact same planar flight and launch step. */
    T_EQ(artf_stationary_flight(WPN_ARTILLERY, 160.0f, 700.0f, 128.0f, true, true), 100);
    /* WPN_ALINE (ebal, speed=1400, 140/frame): d2d=250 takes 2 steps (100ms after launch frame). */
    T_EQ(artf_stationary_flight(WPN_ALINE, 60.0f, 1400.0f, 250.0f, true, false), 100);
}

/* Reproduces retail 1.29.2 F4_hctw_hfoo: stock-shaped Cannon Tower (launchZ=160, speed=700, Qarea=125)
 * firing at a single running Footman (speed=270, col=31) crossing at dy=300 hits on arrival. */
TEST(wc3_artillery_flight, cannon_tower_hits_running_footman_at_release_spot) {
    artfSaved_t saved;
    UnitWeapons_t weapons = {
        .attacksEnabled = 1, .acquisitionRange = 800,
        .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND },
    };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','c','t','w'), .attack[0] = { .speed = 700, .homing = false } };
    unitAttack_t atk = {
        .type = ATK_CHAOS, .weapon = WPN_ARTILLERY, .damageBase = 100, .range = 800, .rangeBuffer = 250,
        .cooldown = 2.5f, .damagePoint = 0.3f, .backswingPoint = 0.3f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .origin = { 0, 0, 160 },
        .projectile = { .speed = 700 }, .areaFull = 50, .areaMedium = 100, .areaSmall = 125,
        .factorMedium = 0.5f, .factorSmall = 0.1f,
    };
    artf_begin(&saved);
    edict_t *holder = G_Spawn(); /* force lower missile slot so missing launch step is exposed */
    edict_t *tower = artf_tower(0, 0, &weapons, &profile, &atk, 800);
    edict_t *foot = artf_unit(1, BZ_WC3_UNIT_FOOTMAN, -270, 300, 420, 31, 270);
    G_FreeEdict(holder);
    T_ASSERT(G_IssueUnitPointOrder(foot, "move", &(vec2_t){ 900, 300 }, false, foot->s.player, 0.0f));
    T_ASSERT(S_OrderAttack(tower, foot));
    artf_step_frames(15);
    T_ASSERT(foot->health.value < 420.0f);
    artf_end(&saved);
}

/* Negative control (1.29.2 P1..P4, B11): WPN_ARTILLERY and WPN_ALINE do not lead moving targets,
 * ignore MissileHoming=1, and deal 0 damage when the primary dodges clear of the blast. */
static void artf_check_no_lead(weaponType_t weapon, bool homing, float speed) {
    artfSaved_t saved;
    UnitWeapons_t weapons = {
        .attacksEnabled = 1, .acquisitionRange = 1150,
        .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND },
    };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','c','t','w'), .attack[0] = { .speed = speed, .homing = homing } };
    unitAttack_t atk = {
        .type = ATK_CHAOS, .weapon = weapon, .damageBase = 100, .range = 1150, .rangeBuffer = 250,
        .cooldown = 5.0f, .damagePoint = 0.1f, .backswingPoint = 0.3f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .origin = { 0, 0, 160 },
        .projectile = { .speed = speed }, .areaFull = 20, .areaMedium = 40, .areaSmall = 60,
        .factorMedium = 0.5f, .factorSmall = 0.25f,
    };
    artf_begin(&saved);
    edict_t *tower = artf_tower(0, 0, &weapons, &profile, &atk, 1150);
    edict_t *runner = artf_unit(1, BZ_WC3_UNIT_FOOTMAN, -200, 500, 500, 16, 350);
    G_BeginMovement(runner);
    runner->movement->nav_state = MOVE_NAV_MOVING;
    runner->movement->heading = 0.0f;
    tower->goalentity = runner;
    attack_ranged(tower);
    tower->wait = 0.01f;
    tower->currentmove->think(tower);
    edict_t *shot = NULL;
    FILTER_EDICTS(e, e->inuse && e->owner == tower && e->movetype == MOVETYPE_FLYMISSILE) shot = e;
    T_NOT_NULL(shot);
    if (shot) {
        T_ASSERT(shot->aiflags & AI_PROJECTILE_FIXED_TARGET);
        /* Aim point equals release-time origin (-200, 500) with zero velocity lead. */
        T_FEQ(G_GetChannel(shot)->origin.x, -200.0f, 0.01f);
        T_FEQ(G_GetChannel(shot)->origin.y, 500.0f, 0.01f);
        /* Dodging clear of Qarea yields 0 damage (no free outer-ring share). */
        runner->s.origin.x = runner->s.origin2.x = 600.0f;
        runner->old_origin = runner->s.origin2;
        artf_step_frames(15);
        T_FEQ(runner->health.value, 500.0f, 0.01f);
    }
    artf_end(&saved);
}

TEST(wc3_artillery_flight, artillery_and_aline_do_not_lead_and_can_be_dodged) {
    artf_check_no_lead(WPN_ARTILLERY, false, 700.0f);
    artf_check_no_lead(WPN_ARTILLERY, true, 700.0f);
    artf_check_no_lead(WPN_ALINE, false, 1400.0f);
    artf_check_no_lead(WPN_ALINE, true, 1400.0f);
}

/* 1.29.2 C1_hctw_buf, C2_hmtm_buf, R3_hgtw_buf, R4_hctw_ovr, C3_hmtm_min:
 * Any pending ranged windup survives target movement up to range + RngBuff and cancels past it.
 * It survives a target that enters minRange too: 1.29.2's Mortar Team fired in all seven such scenes of
 * min-windup.j (#3083), where this test used to expect a cancelled shot. */
static void artf_check_windup(weaponType_t weapon, bool immobile, float range, float min_range,
                              float move_to_x, bool should_fire) {
    artfSaved_t saved;
    UnitWeapons_t weapons = {
        .attacksEnabled = 1, .acquisitionRange = range, .minimumAttackRange = min_range,
        .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND },
    };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','c','t','w'), .attack[0] = { .speed = 900, .homing = true } };
    unitAttack_t atk = {
        .type = ATK_CHAOS, .weapon = weapon, .damageBase = 50, .range = range, .rangeBuffer = 250,
        .cooldown = 2.0f, .damagePoint = 0.3f, .backswingPoint = 0.5f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 900 },
        .areaFull = 50, .areaMedium = 100, .areaSmall = 125, .factorMedium = 0.5f, .factorSmall = 0.1f,
    };
    artf_begin(&saved);
    edict_t *attacker = artf_tower(0, 0, &weapons, &profile, &atk, range);
    if (!immobile) {
        attacker->aiflags &= ~AI_IMMOBILE;
        attacker->collision = 32.0f;
        attacker->runtime.flags &= ~UNIT_BALANCE_BUILDING;
    }
    edict_t *target = artf_unit(1, BZ_WC3_UNIT_FOOTMAN, 500, 0, 500, 16, 0);
    G_SetUnitFlag(target, UNIT_FLAG_PAUSED, true);
    order_attack(attacker, target);
    attacker->currentmove->think(attacker);
    T_ASSERT(attacker->wait > 0.0f);
    target->s.origin.x = target->s.origin2.x = move_to_x;
    gi.LinkEntity(target);
    bool fired = false;
    FOR_LOOP(i, 5) {
        level.time += FRAMETIME;
        attacker->currentmove->think(attacker);
        FILTER_EDICTS(e, e->inuse && e->owner == attacker && e->movetype == MOVETYPE_FLYMISSILE) fired = true;
        if (fired) break;
    }
    T_EQ(fired, should_fire);
    artf_end(&saved);
}

TEST(wc3_artillery_flight, windup_keeps_range_buffer_for_towers_and_artillery_and_ignores_min_range) {
    /* Immobile Cannon Tower (col 64 + target col 16 = 80): range 800 -> edge 820 <= 1050 fires, 1120 > 1050 cancels. */
    artf_check_windup(WPN_ARTILLERY, true, 800.0f, 0.0f, 900.0f, true);
    artf_check_windup(WPN_ARTILLERY, true, 800.0f, 0.0f, 1200.0f, false);
    /* Immobile Guard Tower (WPN_MISSILE, range 700): edge 720 <= 950 fires, 1020 > 950 cancels. */
    artf_check_windup(WPN_MISSILE, true, 700.0f, 0.0f, 800.0f, true);
    artf_check_windup(WPN_MISSILE, true, 700.0f, 0.0f, 1100.0f, false);
    /* Mobile Mortar Team (col 32 + 16 = 48, range 1150, minRange 250): edge 1252 <= 1400 fires, edge 152 < 250 too. */
    artf_check_windup(WPN_ARTILLERY, false, 1150.0f, 250.0f, 1300.0f, true);
    artf_check_windup(WPN_ARTILLERY, false, 1150.0f, 250.0f, 200.0f, true);
}

/* 1.29.2 T1_r0_out & T2_r0_min: when an auto-acquired target leaves max range or enters minRange,
 * a tower retargets the next in-range enemy without waiting for an idle scan and never reacquires
 * an out-of-base-range enemy inside RngBuff while cooling down. */
static void artf_check_retarget(float min_range, float move_r0_to) {
    artfSaved_t saved;
    UnitWeapons_t weapons = {
        .attacksEnabled = 1, .acquisitionRange = 900, .minimumAttackRange = min_range,
        .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND },
    };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','c','t','w'), .attack[0] = { .speed = 700, .homing = false } };
    unitAttack_t atk = {
        .type = ATK_CHAOS, .weapon = WPN_ARTILLERY, .damageBase = 100, .range = 600, .rangeBuffer = 250,
        .cooldown = 1.0f, .damagePoint = 0.3f, .backswingPoint = 0.3f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 700 },
        .areaFull = 20, .areaMedium = 40, .areaSmall = 60, .factorMedium = 0.5f, .factorSmall = 0.25f,
    };
    artf_begin(&saved);
    edict_t *tower = artf_tower(0, 0, &weapons, &profile, &atk, 900);
    edict_t *r0 = artf_unit(1, BZ_WC3_UNIT_FOOTMAN, 420, 0, 500, 16, 0);
    edict_t *r1 = artf_unit(1, BZ_WC3_UNIT_FOOTMAN, 560, 0, 500, 16, 0);
    G_SetUnitFlag(r0, UNIT_FLAG_PAUSED, true);
    G_SetUnitFlag(r1, UNIT_FLAG_PAUSED, true);
    /* Start on r0 and fire one shot so the tower enters cooldown. */
    order_attack(tower, r0);
    uint32_t first_swing = 0, r1_swing = 0;
    bool moved = false;
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
        if (!first_swing && tower->unit_state->attack_cooldown_end_time > level.time) first_swing = level.time;
        /* Once the first shot's backswing finishes, move r0 out of base range (still inside RngBuff) or into minRange. */
        if (first_swing && !moved && level.time >= first_swing + 700) {
            r0->s.origin.x = r0->s.origin2.x = move_r0_to;
            gi.LinkEntity(r0);
            moved = true;
        }
        if (moved && tower->goalentity == r1 && tower->wait > 0.0f && !r1_swing) {
            r1_swing = level.time;
            break;
        }
    }
    T_ASSERT(first_swing > 0);
    T_ASSERT(r1_swing > 0);
    /* Cooldown is 1000ms; waiting for the 500ms idle scan delayed this to >= 1500ms. */
    T_ASSERT(r1_swing - first_swing <= 1200);
    /* Negative control: script interrupt drops combat without immediately reacquiring r1. */
    S_AttackInterrupt(tower);
    T_ASSERT(tower->goalentity == NULL);
    artf_end(&saved);
}

TEST(wc3_artillery_flight, tower_retargets_immediately_when_target_leaves_range_or_enters_min_range) {
    /* Out of base range (600 + 64 + 16 = 680) while inside range + RngBuff (930) and acquire (900). */
    artf_check_retarget(0.0f, 750.0f);
    /* Inside minRange (250 + 64 + 16 = 330). */
    artf_check_retarget(250.0f, 200.0f);
}

/* Front-line Cannon Tower auto-acquiring a column of 5 running Footmen hits the incoming wave with splash. */
TEST(wc3_artillery_flight, front_line_cannon_tower_hits_incoming_wave_with_splash) {
    artfSaved_t saved;
    UnitWeapons_t weapons = {
        .attacksEnabled = 1, .acquisitionRange = 800,
        .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND },
    };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','c','t','w'), .attack[0] = { .speed = 700, .homing = false } };
    unitAttack_t atk = {
        .type = ATK_CHAOS, .weapon = WPN_ARTILLERY, .damageBase = 100, .range = 800, .rangeBuffer = 250,
        .cooldown = 2.5f, .damagePoint = 0.3f, .backswingPoint = 0.3f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .origin = { 0, 0, 160 },
        .projectile = { .speed = 700 }, .areaFull = 50, .areaMedium = 100, .areaSmall = 125,
        .factorMedium = 0.5f, .factorSmall = 0.1f,
    };
    artf_begin(&saved);
    artf_tower(0, 0, &weapons, &profile, &atk, 800);
    edict_t *wave[5];
    FOR_LOOP(i, 5) {
        wave[i] = artf_unit(1, BZ_WC3_UNIT_FOOTMAN, -750.0f - 80.0f * i, 300.0f, 420, 31, 270);
        T_ASSERT(G_IssueUnitPointOrder(wave[i], "move", &(vec2_t){ 900.0f, 300.0f }, false, wave[i]->s.player, 0.0f));
    }
    artf_step_frames(60);
    int damaged = 0;
    float total_loss = 0.0f;
    FOR_LOOP(i, 5) {
        if (wave[i]->health.value < 420.0f) {
            damaged++;
            total_loss += 420.0f - wave[i]->health.value;
        }
    }
    T_ASSERT(damaged >= 3);
    T_ASSERT(total_loss >= 200.0f);
    artf_end(&saved);
}
#endif
