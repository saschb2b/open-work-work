#ifdef BZ_TESTS
/* A player cancelling a unit in a building's queue raises EVENT_PLAYER_UNIT_TRAIN_CANCEL and the building's own
 * EVENT_UNIT_TRAIN_CANCEL. Retail's common.j lists GetTrainedUnitType for TRAIN_START and TRAIN_CANCEL, with the
 * building as GetTriggerUnit, as for the finish events (t_train_finish.c). */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);

/* The events were published on the queued unit, which the cancel frees at once, so the queue dropped them and no
 * train-cancel trigger ever ran. The test cancels through the function the CancelTrain command calls. */
TEST(wc3_custom_maps, train_cancel_names_the_trainer_and_the_type) {
    int32_t const zero = 0, ten = 10;
    float const life = 250.0f; /* the fixture's Farm has no hit points, and a unit without life cannot train */
    unitModification_t tower_mods[] = {
        { .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "h01C" },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&life },
    };
    unitModification_t sell_mods[] = {
        { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','l','u','m'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','f','o','o'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = (void *)&ten },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = 2, .modifications = tower_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','1','C'), .numbeOfModifications = 4, .modifications = sell_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    edict_t *tower = NULL;
    bool ok;

    reset_entities(); setup_test_world();
    mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "globals\n"
        "    integer trigger = 0\n"
        "    integer trained = 0\n"
        "    integer own = 0\n"
        "    unit tower = null\n"
        "endglobals\n"
        "function Cancelled takes nothing returns nothing\n"
        "    set trigger = GetUnitTypeId(GetTriggerUnit())\n"
        "    set trained = GetTrainedUnitType()\n"
        "endfunction\n"
        "function OwnCancel takes nothing returns nothing\n"
        "    if GetTriggerUnit() == tower and GetTrainedUnitType() == 'h01C' then\n"
        "        set own = own + 1\n"
        "    endif\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(trigger == 'h003', \"GetTriggerUnit is the building\")\n"
        "    call BJassAssert(trained == 'h01C', \"GetTrainedUnitType is the cancelled type\")\n"
        "    call BJassAssert(own == 1, \"the building's own train-cancel event fired once\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    set tower = CreateUnit(Player(0), 'h003', 256.0, 192.0, 270.0)\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_CANCEL, null)\n"
        "    call TriggerAddAction(t, function Cancelled)\n"
        "    set t = CreateTrigger()\n"
        "    call TriggerRegisterUnitEvent(t, tower, EVENT_UNIT_TRAIN_CANCEL)\n"
        "    call TriggerAddAction(t, function OwnCancel)\n"
        "    call BJassAssert(IssueImmediateOrderById(tower, 'h01C'), \"the building trains\")\n"
        "endfunction\n");
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','0','3')) tower = ent;
    T_ASSERT(ok);
    T_ASSERT(tower != NULL);
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
    T_ASSERT(G_CancelTrainingQueueItem(tower, 0, true));
    FOR_LOOP(i, 3) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    T_NULL(tower->build);
    T_ASSERT(check_jass("Check"));
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

#endif
