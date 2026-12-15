#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"

/* idle-clock.j isolates the interval between a standing scan and the first swing or approach. */
static void ir_first_attack(bool melee, bool stop) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    edict_t *unit = boulder_unit(melee ? "Hmkg" : "hsor", 0, 0);
    edict_t *foe = boulder_unit("hfoo", 1, 200);
    foe->unit_state->attack1.type = ATK_NONE;
    unit->facing = unit->s.angle = 0;
    if (!melee) {
        unit->unit_state->attack1.range = 600;
        unit->unit_state->attack1.weapon = WPN_MISSILE;
        unit->unit_state->attack1.projectile.speed = 900;
    }
    float const delay = game.constants.reactionDelay;
    game.constants.reactionDelay = 0.25f;
    G_SeedRandom(7); /* 247 ms, past two frames */
    G_UnitAcquire(unit);
    game.constants.reactionDelay = delay;
    T_ASSERT(S_UnitAttackTarget(unit) == foe);
    T_ASSERT(!unit->orders->attack_ordered);
    if (stop) {
        T_ASSERT(unit_issueimmediateorder(unit, "stop"));
        unit->runtime.acquisition_range = 0;
    }
    FOR_LOOP(i, 3) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        bool const ready = i == 2 && !stop;
        T_EQ(unit->unit_state->attack_hit_time > 0, ready && !melee);
        T_EQ(unit->s.origin2.x > 0, ready && melee);
    }
}

TEST(wc3_idle_reaction, first_shot_waits_for_reaction) { ir_first_attack(false, false); }
TEST(wc3_idle_reaction, approach_waits_for_reaction) { ir_first_attack(true, false); }
TEST(wc3_idle_reaction, stop_cancels_pending_shot) { ir_first_attack(false, true); }

TEST(wc3_idle_reaction, spell_replaces_pending_attack_and_reacquires) {
    static UnitAbilities_t const skills = { .abilList = "ACtb" };
    static UnitData_t const data = { .castPoint = 0.47f, .castBackSwing = 0.56f };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(boulder_data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACtb]\nOrder=creepthunderbolt\n"));
    edict_t *unit = boulder_unit("ngst", 0, 0);
    edict_t *foe = boulder_unit("hfoo", 1, 200);
    foe->unit_state->attack1.type = ATK_NONE;
    unit->data.UnitAbilities = &skills;
    unit->data.UnitData = &data;
    unit->mana.value = unit->mana.max_value = 400;
    unit->unit_state->attack1.range = 600;
    float const delay = game.constants.reactionDelay;
    game.constants.reactionDelay = 0.25f;
    G_SeedRandom(7);
    G_UnitAcquire(unit);
    T_ASSERT(unit->orders->react_end > level.time);
    T_ASSERT(unit_issuetargetorder(unit, "creepthunderbolt", foe));
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (S_UnitAttackTarget(unit) == foe) break;
    }
    game.constants.reactionDelay = delay;
    T_EQ(unit->mana.value, 325);
    T_EQ(S_UnitAttackTarget(unit), foe);
    T_ASSERT(unit->orders->react_end >= level.time);
    T_EQ(unit->unit_state->attack_hit_time, 0);
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
