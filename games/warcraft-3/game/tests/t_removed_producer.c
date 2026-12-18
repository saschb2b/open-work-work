#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_training_io.h"

static void rp_run(void (*scenario)(void)) {
    struct game_import saved = training_mute_hud();
    setup_test_world();
    scenario();
    gi = saved;
}

/* 1.29.2, two Town Halls training zero-time Peasants. Removing the left hall at TRAIN_START
 * leaves only the right Peasant and costs 75 gold total. Both START events have a null trainee. */
static void rp_remove(void) {
    int32_t zero = 0;
    unitModification_t mod = { .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = &zero };
    unitData_t unit = { .originalUnitID = FS_SLKKey("hpea"), .numbeOfModifications = 1, .modifications = &mod };
    mapInfo_t info = { .num_originalUnits = 1, .originalUnits = &unit };
    G_SetMapUnitOverrides(&info);
    T_ASSERT(run_test_jass(
        "function Sell takes nothing returns nothing\n"
        "    if GetUnitX(GetTriggerUnit()) < 0. then\n"
        "        call RemoveUnit(GetTriggerUnit())\n"
        "    endif\n"
        "    call BJassAssert(GetTrainedUnitType() == 'hpea', \"queued Peasant type\")\n"
        "    call BJassAssert(GetTrainedUnit() == null, \"queued Peasant has no handle\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_START, null)\n"
        "    call TriggerAddAction(t, function Sell)\n"
        "endfunction\n"));
    player_t *player = G_GetPlayerByNumber(0);
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 200;
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 10;
    edict_t *hall[2], *worker[2];
    FOR_LOOP(i, 2) {
        vec2_t point = { i ? 640.0f : -640.0f, 0 };
        hall[i] = SP_SpawnAtLocationNoBirth(FS_SLKKey("htow"), 0, &point);
        T_NOT_NULL(hall[i]);
        T_ASSERT(SP_TrainUnit(hall[i], FS_SLKKey("hpea")));
        worker[i] = hall[i]->build;
        T_NOT_NULL(worker[i]);
    }
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 50);
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(!hall[0]->inuse && !worker[0]->inuse);
    T_ASSERT(hall[1]->inuse && worker[1]->inuse);
    T_ASSERT(!(worker[1]->s.renderfx & RF_HIDDEN));
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 125);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_FOOD_USED], 1);
    reset_entities();
    G_SetMapUnitOverrides(NULL);
}

/* Counter Strike TD's TRAIN_FINISH sale kills the producer first, then reads the trained unit again.
 * Both towers sell on the same tick, so KillUnit can run another sale inside the first one. */
static void rp_sell(void) {
    int32_t seconds = 1, points = 25, raised = UNIT_DEATH_TYPE_RAISE | UNIT_DEATH_TYPE_DECAY;
    unitModification_t mods[] = {
        { .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = &seconds },
        { .modID = MAKEFOURCC('u','a','b','i'), .type = mod_string, .data = "" },
        { .modID = MAKEFOURCC('u','b','u','i'), .type = mod_string, .data = "" },
        { .modID = MAKEFOURCC('u','d','e','a'), .type = mod_int, .data = &raised }, /* the Peon's stock Death Type */
    };
    unitModification_t producer[] = {
        { .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "o008" },
        { .modID = MAKEFOURCC('u','p','o','i'), .type = mod_int, .data = &points },
    };
    unitData_t custom[] = {
        { .originalUnitID = FS_SLKKey("opeo"), .newUnitID = FS_SLKKey("o008"),
          .numbeOfModifications = 4, .modifications = mods },
        { .originalUnitID = FS_SLKKey("otrb"), .newUnitID = FS_SLKKey("o016"),
          .numbeOfModifications = 2, .modifications = producer },
    };
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->num_userCreatedUnits = 2;
    map->userCreatedUnits = custom;
    G_SetMapUnitOverrides(map);
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) map->players[i].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(
        "function Cancel takes nothing returns nothing\n"
        "    call BJassAssert(GetTrainedUnit() == null, \"cancelled second entry has no trained unit\")\n"
        "endfunction\n"
        "function Explode takes unit u returns nothing\n"
        "    call SetUnitExploded(u, true)\n"
        "    call KillUnit(u)\n"
        "endfunction\n"
        "function IsSale takes nothing returns boolean\n"
        "    return GetUnitTypeId(GetTrainedUnit()) == 'o008'\n"
        "endfunction\n"
        "function Sell takes nothing returns nothing\n"
        "    local player owner\n"
        "    local integer gold\n"
        "    call Explode(GetTriggerUnit())\n"
        "    call Explode(GetTrainedUnit())\n"
        "    set owner = GetOwningPlayer(GetTrainedUnit())\n"
        "    set gold = GetPlayerState(owner, PLAYER_STATE_RESOURCE_GOLD)\n"
        "    set gold = gold + GetUnitPointValueByType(GetUnitTypeId(GetTriggerUnit()))\n"
        "    call SetPlayerState(owner, PLAYER_STATE_RESOURCE_GOLD, gold)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)\n"
        "    call TriggerAddCondition(t, Condition(function IsSale))\n"
        "    call TriggerAddAction(t, function Sell)\n"
        "    set t = CreateTrigger()\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_CANCEL, null)\n"
        "    call TriggerAddAction(t, function Cancel)\n"
        "endfunction\n"));
    player_t *player = G_GetPlayerByNumber(0);
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 100;
    edict_t *tower[2], *dummy[2];
    FOR_LOOP(i, 2) {
        vec2_t point = { i ? 256.0f : -256.0f, 128.0f };
        tower[i] = SP_SpawnAtLocationNoBirth(FS_SLKKey("o016"), 0, &point);
        T_NOT_NULL(tower[i]);
        T_ASSERT(SP_TrainUnit(tower[i], FS_SLKKey("o008")));
        dummy[i] = tower[i]->build;
        T_NOT_NULL(dummy[i]);
    }
    T_ASSERT(SP_TrainUnit(tower[1], FS_SLKKey("o008")));
    edict_t *creep = make_combat_unit(FS_SLKKey("hfoo"), 500, 300, 128);
    creep->s.player = 1;
    creep->targtype = TARG_GROUND;
    gi.LinkEntity(creep);
    UnitWeapons_t weapons = { .attacksEnabled = 1 };
    dummy[1]->data.UnitWeapons = &weapons;
    dummy[1]->runtime.acquisition_range = 500;
    dummy[1]->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10,
        .cooldown = 5, .damagePoint = 0.3f, .range = 90, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    FOR_LOOP(i, 2) {
        /* 1.29.2 lets an exploded building die as usual and leave its ruin (#2764). */
        T_ASSERT(M_IsDead(tower[i]) && !(tower[i]->s.renderfx & RF_HIDDEN));
        T_ASSERT(M_IsDead(dummy[i]) && (dummy[i]->s.renderfx & RF_HIDDEN));
    }
    FOR_LOOP(i, 5) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    FILTER_EDICTS(ent, ent->inuse) {
        T_ASSERT(ent->class_id != FS_SLKKey("o008"));
        T_ASSERT(ent->class_id != FS_SLKKey("o016") || M_IsDead(ent));
    }
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 150);
    T_EQ(creep->health.value, 500);
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    setup_test_world();
}

TEST(wc3_production, a_removed_producer_cannot_finish_its_trainee) { rp_run(rp_remove); }
TEST(wc3_production, a_tower_and_its_sell_dummy_explode_together) { rp_run(rp_sell); }
#endif
