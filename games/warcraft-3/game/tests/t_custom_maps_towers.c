#ifdef BZ_TESTS
/* Regression tests for the Line Tower Wars maps (Line Tower Wars 7, Line Tower War 25.1): towers a map builds from
 * other units through its object data, and towers sold by training a Sell unit in them. See the Line Tower Wars
 * section of docs/games/warcraft-3/custom-map-compatibility.md. No test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

/* Line Tower Wars 7 builds its towers from the Farm (weapsOn 0) and gives them an attack in object data; its creeps
 * are Footmen with uaen 0. The weapons table took no map edits: the towers never fired and the creeps hit the maze.
 * The Farm here has no attack and the Footman one, so the test passes only when the map's edits apply. */
static void weapon_override_units(edict_t **tower, edict_t **creep, edict_t **enemy) {
    *tower = *creep = *enemy = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','0','3')) *tower = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','0','4')) *creep = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) *enemy = ent;
}

TEST(wc3_custom_maps, map_weapon_edits_give_and_take_attacks) {
    static char const weapons[] =
        "ID;PWXL;N;EBB;Y3;X9\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
        "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
        "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K0\nC;Y2;X3;K\"_\"\nC;Y2;X4;K\"normal\"\nC;Y2;X5;K\"_\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"ground,structure,debris,item,ward\"\nC;Y3;X4;K\"normal\"\n"
        "C;Y3;X5;K\"normal\"\nC;Y3;X6;K11\nC;Y3;X7;K90\nC;Y3;X8;K1.35\nC;Y3;X9;K500\nE\n";
    static char const data[] =
        "ID;PWXL;N;EBB;Y3;X3\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
        "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K\"structure\"\nC;Y2;X3;K\"_\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nE\n";
    int32_t const on = 1, off = 0, damage = 23, range = 600;
    float const cooldown = 0.9f, acquire = 700.0f;
    unitModification_t tower_mods[] = {
        { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = (void *)&on },
        { .modID = MAKEFOURCC('u','a','1','g'), .type = mod_string, .data = "ground,air" },
        { .modID = MAKEFOURCC('u','a','1','t'), .type = mod_string, .data = "pierce" },
        { .modID = MAKEFOURCC('u','a','1','w'), .type = mod_string, .data = "instant" },
        { .modID = MAKEFOURCC('u','a','1','b'), .type = mod_int, .data = (void *)&damage },
        { .modID = MAKEFOURCC('u','a','1','r'), .type = mod_int, .data = (void *)&range },
        { .modID = MAKEFOURCC('u','a','1','c'), .type = mod_real, .data = (void *)&cooldown },
        { .modID = MAKEFOURCC('u','a','c','q'), .type = mod_real, .data = (void *)&acquire },
    };
    unitModification_t creep_mods[] = { { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = (void *)&off } };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = 8, .modifications = tower_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','4'), .numbeOfModifications = 1, .modifications = creep_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    slkTestData_t *rows = parse_slk_string(weapons), *data_rows = parse_slk_string(data), *old_rows, *old_data;
    cstring_t filename = Test_TempPath("wc3-map-weapons-save-test.bin");
    edict_t *tower, *creep, *enemy;
    bool ok;

    reset_entities(); setup_test_world();
    old_rows = G_SetSLKRows("UnitWeapons", rows);
    old_data = G_SetSLKRows("UnitData", data_rows);
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call CreateUnit(Player(0), 'h003', 0.0, 0.0, 270.0)\n"
        "    call CreateUnit(Player(0), 'h004', 0.0, 400.0, 270.0)\n"
        "    call CreateUnit(Player(1), 'hfoo', 300.0, 0.0, 270.0)\n"
        "endfunction\n");
    weapon_override_units(&tower, &creep, &enemy);
    T_ASSERT(ok);
    T_ASSERT(tower && creep && enemy);
    if (tower && creep && enemy) {
        T_EQ(tower->data.UnitWeapons->attacksEnabled, 1);
        T_EQ(tower->unit_state->attack1.targetsAllowed, WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR);
        T_EQ(tower->unit_state->attack1.type, ATK_PIERCE);
        T_EQ(tower->unit_state->attack1.damageBase, 23);
        T_FEQ(tower->unit_state->attack1.range, 600.0f, 0.001f);
        T_FEQ(tower->unit_state->attack1.cooldown, 0.9f, 0.001f);
        T_ASSERT(S_AttackCanTarget(tower, enemy));
        T_ASSERT(G_FindNearestEnemy(tower, 700.0f) == enemy);
        T_EQ(creep->data.UnitWeapons->attacksEnabled, 0);
        T_ASSERT(!S_AttackCanTarget(creep, enemy));
        T_ASSERT(!S_UnitAttackSlotEnabled(creep, 0));
        T_ASSERT(S_AttackCanTarget(enemy, creep));
        /* The edits live in the map, not the save: loading binds the units to the same rows again. */
        T_ASSERT(WriteGame(filename));
        T_ASSERT(ReadGame(filename));
        weapon_override_units(&tower, &creep, &enemy);
        T_ASSERT(tower && creep && enemy);
        if (tower && creep && enemy) {
            T_EQ(tower->unit_state->attack1.damageBase, 23);
            T_ASSERT(S_AttackCanTarget(tower, enemy));
            T_ASSERT(!S_AttackCanTarget(creep, enemy));
        }
        remove(filename);
    }
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    G_SetSLKRows("UnitWeapons", old_rows);
    G_SetSLKRows("UnitData", old_data);
    free_slk_rows(data_rows);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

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
