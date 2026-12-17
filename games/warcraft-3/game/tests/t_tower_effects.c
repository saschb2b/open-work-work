#ifdef BZ_TESTS
#include "t_utils.h"

bool check_jass(cstring_t function);

/* The firing range in tools/oww_tower_bench.py, with a second Slow Poison alias for a non-stock pulse. */
static char const tbe_rows[] =
    "ID;PWXL;N;E\nB;X10;Y9;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"DataA1\"\n"
    "C;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"targs1\"\nC;X10;K\"Area1\"\n"
    "C;Y2;X1;K\"AIcb\"\nC;X2;K\"AIcb\"\nC;X3;K1\nC;X4;K5\nC;X5;K5\nC;X6;K5\nC;X8;K\"BIcb\"\n"
    "C;Y3;X1;K\"Aspo\"\nC;X2;K\"Aspo\"\nC;X3;K1\nC;X4;K5\nC;X5;K4\nC;X6;K0.5\nC;X7;K0.25\n"
    "C;X8;K\"Bspo,Bssd\"\nC;X9;K\"air,ground,organic\"\n"
    "C;Y4;X1;K\"A0sp\"\nC;X2;K\"Aspo\"\nC;X3;K1\nC;X4;K2\nC;X5;K7\nC;X6;K0.2\nC;X7;K0.1\n"
    "C;X8;K\"Bspo,Bssd\"\nC;X9;K\"air,ground,organic\"\n"
    "C;Y5;X1;K\"Apoi\"\nC;X2;K\"Apoi\"\nC;X3;K1\nC;X4;K10\nC;X5;K4\nC;X8;K\"Bpoi,Bpsd\"\n"
    "C;Y6;X1;K\"Afra\"\nC;X2;K\"Afra\"\nC;X3;K1\nC;X4;K5\nC;X8;K\"Bfro\"\n"
    "C;Y7;X1;K\"A0fb\"\nC;X2;K\"AIfb\"\nC;X3;K1\nC;X5;K13\nC;X10;K100\n"
    "C;Y8;X1;K\"Afbk\"\nC;X2;K\"Afbk\"\nC;X3;K1\nC;X5;K20\nC;X6;K1\n"
    "C;Y9;X1;K\"AIpb\"\nC;X2;K\"AIpb\"\nC;X3;K1\nC;X5;K5\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    UnitAbilities_t abilities;
    edict_t *tower, *victim;
} towerEffectTest_t;

static edict_t *tbe_victim(float x) {
    static UnitBalance_t const balance = {0};
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    u->data.UnitBalance = &balance;
    u->spawn_time = level.time;
    u->s.player = 1;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 500;
    u->unit_state->armor_value = 0;
    u->stand = unit_stand;
    return u;
}

static void tbe_begin(towerEffectTest_t *fix, cstring_t abilities) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    fix->rows = parse_slk_string(tbe_rows);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->tower = alloc_test_unit(MAKEFOURCC('h','g','t','w'), 0, 0);
    fix->tower->spawn_time = level.time;
    fix->tower->s.player = 0;
    fix->tower->svflags |= SVF_MONSTER;
    fix->tower->stand = unit_stand;
    fix->abilities = MAKE(UnitAbilities_t, .abilList = abilities);
    fix->tower->data.UnitAbilities = &fix->abilities;
    fix->tower->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_CHAOS, .weapon = WPN_MISSILE,
                                         .targetsAllowed = WC3_TARGET_FLAG_GROUND, .range = 700);
    fix->victim = tbe_victim(384);
}

static void tbe_end(towerEffectTest_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

static void tbe_shoot(towerEffectTest_t *fix, weaponType_t weapon) {
    edict_t *tower = fix->tower;
    unitAttack_t *attack = &tower->unit_state->attack1;
    tower->goalentity = fix->victim;
    tower->unit_state->attack_target_spawn_time = fix->victim->spawn_time;
    attack->weapon = weapon;
    attack->damageBase = 100;
    attack->damagePoint = 0.1f;
    attack->cooldown = 1;
    attack->projectile.speed = 1200;
    attack->areaFull = 192;
    S_UnitAbilityEvent(tower, A_UNIT_INIT);
    attack_ranged(tower);
    tower->wait = 0.01f;
    tower->currentmove->think(tower);
    T_ASSERT(tower->unit_state->attack_cooldown_end_time > level.time);
    FILTER_EDICTS(shot, shot->inuse && shot->owner == tower && shot->movetype == MOVETYPE_FLYMISSILE) {
        FOR_LOOP(i, 10) {
            if (!shot->inuse || shot->movetype != MOVETYPE_FLYMISSILE) break;
            level.time += 100;
            level.framenum++;
            SV_Physics_Toss(shot);
        }
    }
}

TEST(wc3_tower_effects, fire_orb_replaces_the_splash_rings_with_its_own_radius_and_damage) {
    towerEffectTest_t fix;
    tbe_begin(&fix, "A0fb");
    edict_t *near = tbe_victim(448), *outside = tbe_victim(544);
    tbe_shoot(&fix, WPN_MSPLASH);
    T_FEQ(fix.victim->health.value, 387, 0.001f);
    T_FEQ(near->health.value, 487, 0.001f);
    T_FEQ(outside->health.value, 500, 0.001f);
    tbe_end(&fix);
}

TEST(wc3_tower_effects, incompatible_innate_orbs_start_attacks_without_landing_a_hit) {
    static weaponType_t const weapons[] = { WPN_MBOUNCE, WPN_MLINE };
    FOR_LOOP(i, sizeof(weapons) / sizeof(weapons[0])) {
        towerEffectTest_t fix;
        tbe_begin(&fix, "AIcb");
        tbe_shoot(&fix, weapons[i]);
        T_FEQ(fix.victim->health.value, 500, 0.001f);
        tbe_end(&fix);
    }
    towerEffectTest_t fix;
    tbe_begin(&fix, "AIpb");
    fix.tower->unit_state->attack1.weapon = WPN_NORMAL;
    S_ResolveAttackHit(fix.tower, fix.victim, 105);
    T_FEQ(fix.victim->health.value, 500, 0.001f);
    fix.tower->unit_state->attack1.weapon = WPN_MISSILE;
    S_ResolveAttackHit(fix.tower, fix.victim, 105);
    T_FEQ(fix.victim->health.value, 395, 0.001f);
    tbe_end(&fix);
}

TEST(wc3_tower_effects, bare_bounce_uses_weapon_count_radius_and_loss) {
    towerEffectTest_t fix;
    tbe_begin(&fix, "");
    edict_t *near = tbe_victim(448), *next = tbe_victim(544), *outside = tbe_victim(800);
    unitAttack_t *attack = &fix.tower->unit_state->attack1;
    attack->maxTargets = 4;
    attack->areaFull = 200;
    attack->damageLoss = 0.5f;
    S_ResolveAttackHit(fix.tower, fix.victim, 100);
    T_FEQ(near->health.value, 500, 0.001f);
    attack->weapon = WPN_MBOUNCE;
    S_ResolveAttackHit(fix.tower, fix.victim, 100);
    T_FEQ(fix.victim->health.value, 300, 0.001f);
    T_FEQ(near->health.value, 450, 0.001f);
    T_FEQ(next->health.value, 475, 0.001f);
    T_FEQ(outside->health.value, 500, 0.001f);
    attack->maxTargets = 2;
    attack->damageLoss = 0;
    S_ResolveAttackHit(fix.tower, fix.victim, 100);
    T_FEQ(near->health.value, 350, 0.001f);
    T_FEQ(next->health.value, 475, 0.001f);
    tbe_end(&fix);
}

TEST(wc3_tower_effects, spawn_and_removal_balance_both_weapons) {
    towerEffectTest_t fix;
    tbe_begin(&fix, "A0fb");
    S_UnitAbilityEvent(fix.tower, A_UNIT_INIT);
    T_FEQ(fix.tower->unit_state->attack1.temporaryDamageBonus, 13, 0.001f);
    T_FEQ(fix.tower->unit_state->attack2.temporaryDamageBonus, 13, 0.001f);
    T_ASSERT(G_ActorRemoveSkill(fix.tower, MAKEFOURCC('A','0','f','b')));
    T_FEQ(fix.tower->unit_state->attack1.temporaryDamageBonus, 0, 0.001f);
    T_FEQ(fix.tower->unit_state->attack2.temporaryDamageBonus, 0, 0.001f);
    tbe_end(&fix);
}

TEST(wc3_tower_effects, corruption_reduces_armor_for_the_first_missile) {
    towerEffectTest_t fix;
    tbe_begin(&fix, "AIcb");
    S_ResolveAttackHit(fix.tower, fix.victim, 105);
    T_FEQ(G_UnitArmorValue(fix.victim), -5, 0.001f);
    T_FEQ(fix.victim->health.value, 500 - 132.94f, 0.01f);
    tbe_end(&fix);
}

TEST(wc3_tower_effects, splash_corruption_marks_the_target_without_reducing_armor) {
    towerEffectTest_t fix;
    tbe_begin(&fix, "AIcb");
    fix.tower->unit_state->attack1.weapon = WPN_MSPLASH;
    S_ResolveAttackHit(fix.tower, fix.victim, 105);
    T_ASSERT(S_UnitHasStatus(fix.victim, FS_SLKKey("BIcb")));
    T_FEQ(G_UnitArmorValue(fix.victim), 0, 0.001f);
    T_FEQ(fix.victim->health.value, 395, 0.001f);
    fix.tower->unit_state->attack1.weapon = WPN_MISSILE;
    S_ResolveAttackHit(fix.tower, fix.victim, 105);
    T_FEQ(G_UnitArmorValue(fix.victim), -5, 0.001f);
    T_FEQ(fix.victim->health.value, 395 - 132.94f, 0.01f);
    tbe_end(&fix);
}

TEST(wc3_tower_effects, direct_weapons_apply_corruption_and_the_first_poison_pulse) {
    static weaponType_t const weapons[] = { WPN_NORMAL, WPN_INSTANT };
    FOR_LOOP(i, sizeof(weapons) / sizeof(weapons[0])) {
        towerEffectTest_t fix;
        tbe_begin(&fix, "AIcb");
        fix.tower->unit_state->attack1.weapon = weapons[i];
        S_ResolveAttackHit(fix.tower, fix.victim, 105);
        T_FEQ(fix.victim->health.value, 500 - 132.94f, 0.01f);
        fix.abilities.abilList = "Apoi";
        edict_t *victim = tbe_victim(500);
        S_ResolveAttackHit(fix.tower, victim, 100);
        level.time += 100;
        G_RunEntity(victim);
        T_FEQ(victim->health.value, 396, 0.001f);
        tbe_end(&fix);
    }
}

TEST(wc3_tower_effects, area_weapons_skip_poison_and_feedback_even_on_the_primary) {
    static weaponType_t const weapons[] = { WPN_MSPLASH, WPN_MBOUNCE, WPN_MLINE, WPN_ARTILLERY, WPN_ALINE };
    FOR_LOOP(i, sizeof(weapons) / sizeof(weapons[0])) {
        towerEffectTest_t fix;
        tbe_begin(&fix, "Aspo,Afbk");
        fix.tower->unit_state->attack1.weapon = weapons[i];
        fix.victim->mana.value = fix.victim->mana.max_value = 100;
        S_ResolveAttackHit(fix.tower, fix.victim, 100);
        T_FEQ(fix.victim->health.value, 400, 0.001f);
        T_FEQ(fix.victim->mana.value, 100, 0.001f);
        T_FEQ(S_SlowPoisonMoveReduction(fix.victim), 0, 0.001f);
        tbe_end(&fix);
    }
}

TEST(wc3_tower_effects, artillery_applies_frost_but_ignores_corruption) {
    towerEffectTest_t fix;
    tbe_begin(&fix, "Afra");
    fix.tower->unit_state->attack1.weapon = WPN_ARTILLERY;
    S_ResolveAttackHit(fix.tower, fix.victim, 100);
    T_ASSERT(S_UnitHasStatus(fix.victim, MAKEFOURCC('B','f','r','o')));
    fix.abilities.abilList = "AIcb";
    edict_t *victim = tbe_victim(500);
    S_ResolveAttackHit(fix.tower, victim, 105);
    T_FEQ(G_UnitArmorValue(victim), 0, 0.001f);
    tbe_end(&fix);
}

/* Retail's zero callback sees the old buff state. The weapon event already sees the slow.
 * The combined magic and physical filter returns none, even with a visible Bfro. */
TEST(wc3_tower_effects, frost_notifies_before_a_missile_and_after_splash) {
    towerEffectTest_t fix;
    tbe_begin(&fix, "Afra");
    T_ASSERT(run_test_jass(
        "globals\n unit v\n integer n = 0\n boolean valid = true\nendglobals\n"
        "function Record takes nothing returns nothing\n"
        " set n = n + 1\n"
        " if n == 1 then\n"
        "  set valid = GetEventDamage() == 0.0 and GetUnitAbilityLevel(v,'Bfro') == 0\n"
        " elseif n == 2 or n == 3 then\n"
        "  set valid = valid and GetEventDamage() > 0.0 and GetUnitAbilityLevel(v,'Bfro') == 1\n"
        " else\n  set valid = valid and GetEventDamage() == 0.0\n endif\nendfunction\n"
        "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
        " set v = CreateUnit(Player(1),'hfoo',384,128,0)\n call SetUnitUserData(v,81)\n"
        " call TriggerRegisterUnitEvent(t,v,EVENT_UNIT_DAMAGED)\n call TriggerAddAction(t,function Record)\nendfunction\n"
        "function Verify takes nothing returns nothing\n"
        " call BJassAssert(n == 4 and valid,\"missile and splash effect order\")\n"
        " call BJassAssert(UnitCountBuffsEx(v,false,true,false,false,false,true,false) == 1,\"frost present\")\n"
        " call BJassAssert(UnitCountBuffsEx(v,false,true,true,true,false,true,false) == 0,\"both kinds\")\n"
        "endfunction\n"));
    edict_t *target = NULL;
    FILTER_EDICTS(u, u->inuse && u->user_data == 81) target = u;
    T_ASSERT(target);
    if (target) {
        target->health.value = target->health.max_value = 500;
        target->targtype = TARG_GROUND;
        S_ResolveAttackHit(fix.tower, target, 100);
        fix.tower->unit_state->attack1.weapon = WPN_MSPLASH;
        S_ResolveAttackHit(fix.tower, target, 100);
        T_ASSERT(check_jass("Verify"));
    }
    tbe_end(&fix);
}

TEST(wc3_tower_effects, missile_poison_starts_on_impact_and_refresh_keeps_the_next_pulse) {
    static cstring_t const effects[] = { "Aspo", "Apoi", "A0sp" };
    FOR_LOOP(i, sizeof(effects) / sizeof(effects[0])) {
        towerEffectTest_t fix;
        tbe_begin(&fix, effects[i]);
        float const dose = i == 2 ? 7 : 4;
        S_ResolveAttackHit(fix.tower, fix.victim, 100);
        level.time = 1100;
        G_RunEntity(fix.victim);
        T_FEQ(fix.victim->health.value, 400 - dose, 0.001f);
        level.time = 1500;
        S_ResolveAttackHit(fix.tower, fix.victim, 100);
        level.time = 1900;
        G_RunEntity(fix.victim);
        T_FEQ(fix.victim->health.value, 300 - dose, 0.001f);
        level.time = 2100;
        G_RunEntity(fix.victim);
        T_FEQ(fix.victim->health.value, 300 - 2*dose, 0.001f);
        if (i == 2) {
            T_FEQ(S_SlowPoisonMoveReduction(fix.victim), 0.2f, 0.001f);
            level.time = 3100;
            G_RunEntity(fix.victim);
            level.time = 4100;
            G_RunEntity(fix.victim);
            T_FEQ(fix.victim->health.value, 300 - 3*dose, 0.001f);
            T_FEQ(S_SlowPoisonMoveReduction(fix.victim), 0, 0.001f);
        }
        tbe_end(&fix);
    }
}
#endif
