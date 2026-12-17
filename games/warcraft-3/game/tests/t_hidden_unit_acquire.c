#ifdef BZ_TESTS
/*
 * t_hidden_unit_acquire.c — ShowUnit(u, false) stops idle auto-acquisition while preserving
 * explicit orders (#2738, Legion TD hidden h00M towers killing Crabs).
 *
 * Measured in retail 1.29.2 (td-wave.j pairs 6 and 7): a Guard Tower hidden via ShowUnit(u, false)
 * beside an enemy Footman starts 0 attacks; unhiding it lets it acquire and fire; a Guard Tower
 * already executing an explicit IssueTargetOrder("attack") keeps firing while hidden.
 */
#include "t_utils.h"

static void hua_arm(edict_t *att, edict_t *foe) {
    foe->targtype = TARG_GROUND;
    foe->collision = 16.0f;
    foe->health.value = foe->health.max_value = 5000.0f;
    att->targtype = TARG_GROUND;
    att->collision = 16.0f;
    att->aiflags |= AI_IMMOBILE;
    att->runtime.acquisition_range = 500.0f;
    att->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    att->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL,
        .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 0.8f,
        .damagePoint = 0.2f, .backswingPoint = 0.2f, .range = 300.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
}

static edict_t *hua_find(uint32_t player) {
    FILTER_EDICTS(e, e->inuse && e->unit_state && e->s.player == player) return e;
    return NULL;
}

static uint32_t hua_run(edict_t *att, uint32_t frames) {
    uint32_t seen = level.events.write, attacks = 0;
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type == EVENT_PLAYER_UNIT_ATTACKED && e->source == att) attacks++;
        }
    }
    return attacks;
}

static void hua_setup(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
}

TEST(wc3_hidden_unit_acquire, script_hidden_unit_does_not_auto_acquire_until_shown) {
    hua_setup();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit hua_tower = null\n"
        "endglobals\n"
        "function hua_show takes nothing returns nothing\n"
        "  call ShowUnit(hua_tower, true)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit foe\n"
        "  call FogEnable(false)\n"
        "  call FogMaskEnable(false)\n"
        "  set hua_tower = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call ShowUnit(hua_tower, false)\n"
        "  set foe = CreateUnit(Player(1), 'hfoo', 150.0, 0.0, 180.0)\n"
        "  call PauseUnit(foe, true)\n"
        "endfunction\n"));
    edict_t *att = hua_find(0), *foe = hua_find(1);
    T_NOT_NULL(att);
    T_NOT_NULL(foe);
    if (!att || !foe) return;
    hua_arm(att, foe);
    T_EQ(hua_run(att, 20), 0u);
    jass_callbyname(level.vm, "hua_show", false);
    T_ASSERT(hua_run(att, 20) >= 2u);
}

TEST(wc3_hidden_unit_acquire, script_hidden_unit_keeps_explicit_attack_order) {
    hua_setup();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit hua_exp_t = null\n"
        "  unit hua_exp_f = null\n"
        "endglobals\n"
        "function hua_go takes nothing returns nothing\n"
        "  call IssueTargetOrder(hua_exp_t, \"attack\", hua_exp_f)\n"
        "  call ShowUnit(hua_exp_t, false)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call FogEnable(false)\n"
        "  call FogMaskEnable(false)\n"
        "  set hua_exp_t = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set hua_exp_f = CreateUnit(Player(1), 'hfoo', 150.0, 0.0, 180.0)\n"
        "  call PauseUnit(hua_exp_f, true)\n"
        "endfunction\n"));
    edict_t *att = hua_find(0), *foe = hua_find(1);
    T_NOT_NULL(att);
    T_NOT_NULL(foe);
    if (!att || !foe) return;
    hua_arm(att, foe);
    jass_callbyname(level.vm, "hua_go", false);
    T_ASSERT(hua_run(att, 25) >= 2u);
}

#endif
