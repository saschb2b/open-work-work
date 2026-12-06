#ifdef BZ_TESTS
/* A building that finishes training raises its train-finish events with itself as the triggering unit and the new
 * unit as the trained one (docs/games/warcraft-3/custom-map-compatibility.md, Line Tower Wars). The test recreates
 * the map's construct in a small script; it names no map and reads no archive. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);

/* Line Tower War 25.1 sells a tower by training its Sell unit (h01C) in it. On EVENT_PLAYER_UNIT_TRAIN_FINISH the map
 * removes GetTriggerUnit(), the tower, and GetTrainedUnit(), then pays the removed tower's point value. The event
 * named the trained unit as its triggering unit, so the map removed the Sell unit twice, paid its point value and
 * left the tower standing; the trainer's own EVENT_UNIT_TRAIN_FINISH never fired. A second tower, which the map's
 * trigger here leaves alone, carries the unit event, so the check does not depend on which event runs first. */
TEST(wc3_custom_maps, train_finish_names_the_trainer) {
    int32_t const zero = 0, one = 1, tower_points = 30, sell_points = 100;
    float const tower_life = 250.0f;
    unitModification_t tower_mods[] = {
        { .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "h01C" },
        { .modID = MAKEFOURCC('u','p','o','i'), .type = mod_int, .data = (void *)&tower_points },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&tower_life },
    };
    unitModification_t sell_mods[] = {
        { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','l','u','m'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','f','o','o'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','b','l','d'), .type = mod_int, .data = (void *)&one },
        { .modID = MAKEFOURCC('u','p','o','i'), .type = mod_int, .data = (void *)&sell_points },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = 3, .modifications = tower_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','1','C'), .numbeOfModifications = 5, .modifications = sell_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    uint32_t towers = 0, sells = 0;
    bool ok;

    reset_entities(); setup_test_world();
    mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "globals\n"
        "    integer trainer = 0\n"
        "    integer trained = 0\n"
        "    integer refund = 0\n"
        "    integer gold = 0\n"
        "    integer own = 0\n"
        "    unit keep = null\n"
        "endglobals\n"
        "function Sell takes nothing returns nothing\n"
        "    if GetTrainedUnitType() == 'h01C' and GetTriggerUnit() != keep then\n"
        "        set trainer = GetUnitTypeId(GetTriggerUnit())\n"
        "        set trained = GetUnitTypeId(GetTrainedUnit())\n"
        "        call RemoveUnit(GetTriggerUnit())\n"
        "        call RemoveUnit(GetTrainedUnit())\n"
        "        set refund = GetUnitPointValue(GetTriggerUnit())\n"
        "        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, gold + refund)\n"
        "    endif\n"
        "endfunction\n"
        "function OwnFinish takes nothing returns nothing\n"
        "    if GetTriggerUnit() == keep and GetTrainedUnitType() == 'h01C' then\n"
        "        set own = own + 1\n"
        "    endif\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(trainer == 'h003', \"GetTriggerUnit is the tower that trained\")\n"
        "    call BJassAssert(trained == 'h01C', \"GetTrainedUnit is the Sell unit\")\n"
        "    call BJassAssert(refund == 30, \"the refund is the removed tower's point value\")\n"
        "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) == gold + 30, \"paid 30\")\n"
        "    call BJassAssert(own == 1, \"the tower's own train-finish event fired once\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local unit tower = CreateUnit(Player(0), 'h003', 256.0, 192.0, 270.0)\n"
        "    local trigger t = CreateTrigger()\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)\n"
        "    call TriggerAddAction(t, function Sell)\n"
        "    set t = CreateTrigger()\n"
        "    set keep = CreateUnit(Player(0), 'h003', -256.0, 192.0, 270.0)\n"
        "    set gold = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)\n"
        "    call TriggerRegisterUnitEvent(t, keep, EVENT_UNIT_TRAIN_FINISH)\n"
        "    call TriggerAddAction(t, function OwnFinish)\n"
        "    call BJassAssert(IssueImmediateOrderById(tower, 'h01C'), \"the tower trains its Sell unit\")\n"
        "    call BJassAssert(IssueImmediateOrderById(keep, 'h01C'), \"the kept tower trains one too\")\n"
        "endfunction\n");
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 40) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == MAKEFOURCC('h','0','0','3')) towers++;
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == MAKEFOURCC('h','0','1','C')) sells++;
    T_ASSERT(ok);
    T_EQ(towers, 1);
    T_EQ(sells, 1);
    T_ASSERT(check_jass("Check"));
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

#endif
