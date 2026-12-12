/*
 * test_editor_jassgen_callbacks.c - the functions World Editor 1.29.2 nests out of a GUI trigger's functions when it
 * writes war3map.j (w3_jassgen_nest.c, docs/editor/trigger-callbacks.md): a filter's boolean function
 * (Condition(function ...)), GetBooleanAnd's and GetBooleanOr's operands, a code parameter's function, the bodies (A)
 * of ForForceMultiple, ForGroupMultiple and the Enum*Multiple blocks, the conditions (C) of IfThenElseMultiple,
 * AndMultiple and OrMultiple, IfThenElse and the loops written in line, and calls nested as parameters without the
 * spaces of a statement's. A Reign of Chaos trigger (war3map.wtg version 4: the single forms) and a The Frozen
 * Throne one (version 7: the blocks), each written whole and compared with the text World Editor writes, before and
 * after a round trip through the trigger files. The trigger data is the test's own: one block's _ScriptName is no
 * retail one, so the call's name cannot come from a list in C.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_jassgen.h"

/* UI\TriggerData.txt, cut to the functions the triggers below name; the operators between double quotes as retail
 * holds them, EnumDestructablesInCircleBJMultiple called EnumDestructablesInCircleTest in the script, where retail's
 * data says EnumDestructablesInCircleBJ. */
static cstring_t const tj_data =
    "[TriggerTypes]\n"
    "integer=0,1,1,WESTRING_TRIGTYPE_integer\n"
    "real=0,1,1,WESTRING_TRIGTYPE_real\n"
    "boolean=0,1,1,WESTRING_TRIGTYPE_boolean\n"
    "string=0,1,1,WESTRING_TRIGTYPE_string\n"
    "StringExt=0,0,0,WESTRING_TRIGTYPE_string,string\n"
    "unitcode=0,1,1,WESTRING_TRIGTYPE_unitcode,integer\n"
    "integervar=1,0,0,WESTRING_TRIGTYPE_integer,integer\n"
    "[TriggerParams]\n"
    "OperatorEqual=0,ComparisonOperator,\"==\",WESTRING_OPERATOR_EQ\n"
    "OperatorGreater=0,ComparisonOperator,\">\",WESTRING_OPERATOR_GT\n"
    "OperatorEqualENE=0,EqualNotEqualOperator,\"==\",WESTRING_OPERATOR_EQ\n"
    "OperatorNotEqualENE=0,EqualNotEqualOperator,\"!=\",WESTRING_OPERATOR_NE\n"
    "OperatorAdd=0,ArithmeticOperator,\"+\",WESTRING_OPERATOR_ADD\n"
    "PlayerSlotStateEmpty=0,playerslotstate,PLAYER_SLOT_STATE_EMPTY,WESTRING_PLAYERSLOTSTATE_EMPTY\n"
    "[TriggerEvents]\n"
    "TriggerRegisterTimerEventSingle=0,real\n"
    "[TriggerConditions]\n"
    "OperatorCompareInteger=0,integer,ComparisonOperator,integer\n"
    "OperatorCompareBoolean=0,boolean,EqualNotEqualOperator,boolean\n"
    "OperatorCompareUnitCode=0,unitcode,EqualNotEqualOperator,unitcode\n"
    "OperatorComparePlayerSlotStatus=0,playerslotstate,EqualNotEqualOperator,playerslotstate\n"
    "GetBooleanAnd=0,boolcall,boolcall\n"
    "GetBooleanOr=0,boolcall,boolcall\n"
    "AndMultiple=1,nothing\n"
    "OrMultiple=1,nothing\n"
    "[TriggerActions]\n"
    "DoNothing=0,nothing\n"
    "ReturnAction=0,nothing\n"
    "SetVariable=0,AnyGlobal,Null\n"
    "WaitForCondition=1,boolexpr,real\n"
    "IfThenElseMultiple=1,nothing\n"
    "IfThenElse=0,boolexpr,code,code\n"
    "ForLoopAMultiple=1,integer,integer\n"
    "ForLoopA=0,integer,integer,code\n"
    "ForLoopVarMultiple=1,integervar,integer,integer\n"
    "ForForceMultiple=1,force\n"
    "_ForForceMultiple_ScriptName=ForForce\n"
    "ForForce=0,force,code\n"
    "ForGroupMultiple=1,group\n"
    "_ForGroupMultiple_ScriptName=ForGroupBJ\n"
    "ForGroup=0,group,code\n"
    "_ForGroup_ScriptName=ForGroupBJ\n"
    "EnumDestructablesInRectAllMultiple=1,rect\n"
    "_EnumDestructablesInRectAllMultiple_ScriptName=EnumDestructablesInRectAll\n"
    "EnumDestructablesInRectAll=0,rect,code\n"
    "EnumDestructablesInCircleBJMultiple=1,real,location\n"
    "_EnumDestructablesInCircleBJMultiple_ScriptName=EnumDestructablesInCircleTest\n"
    "EnumItemsInRectBJMultiple=1,rect\n"
    "_EnumItemsInRectBJMultiple_ScriptName=EnumItemsInRectBJ\n"
    "DisplayTextToForce=0,force,StringExt\n"
    "CustomVictoryBJ=0,player,boolean,boolean\n"
    "KillUnit=0,unit\n"
    "SetUnitInvulnerable=0,unit,boolean\n"
    "KillDestructable=0,destructable\n"
    "RemoveItem=0,item\n"
    "AddTriggerEvent=0,trigger,eventcall\n"
    "[TriggerCalls]\n"
    "GetPlayersAll=0,0,force\n"
    "GetPlayersMatching=0,0,force,boolexpr\n"
    "GetFilterPlayer=0,0,player\n"
    "GetEnumPlayer=0,0,player\n"
    "GetPlayerSlotState=0,0,playerslotstate,player\n"
    "GetPlayableMapRect=0,0,rect\n"
    "GetRectCenter=0,0,location,rect\n"
    "GetUnitsInRectMatching=0,0,group,rect,boolexpr\n"
    "GetUnitsOfTypeIdAll=0,0,group,unitcode\n"
    "GetFilterUnit=0,0,unit\n"
    "GetEnumUnit=0,0,unit\n"
    "GetUnitTypeId=0,0,unitcode,unit\n"
    "IsUnitAliveBJ=0,0,boolean,unit\n"
    "GetEnumDestructable=0,0,destructable\n"
    "GetEnumItem=0,0,item\n"
    "GetForLoopIndexA=0,0,integer\n"
    "GetTriggeringTrigger=0,0,trigger\n"
    "OperatorString=0,0,string,string,string\n"
    "OperatorInt=0,0,integer,integer,ArithmeticOperator,integer\n";

/* war3map.wtg's records built in place: a parameter of a type with its value, a parameter's function (kind: a call,
 * a filter's or operand's condition, a code parameter's action), a function with its parameters and lists. */
#define S_(s) ((char *)(s))
#define TJ_N(T, ...) (sizeof((T[]){ __VA_ARGS__ }) / sizeof(T))
#define TJ_PARAMS(...) .params = (wtgParam_t[]){ __VA_ARGS__ }, .params_count = TJ_N(wtgParam_t, __VA_ARGS__)
#define TJ_SUBS(...) .subs = (wtgFunc_t[]){ __VA_ARGS__ }, .subs_count = TJ_N(wtgFunc_t, __VA_ARGS__)
#define TJ_STR(v) { .type = WTG_STRING, .value = S_(v) }
#define TJ_PRE(v) { .type = WTG_PRESET, .value = S_(v) }
#define TJ_VAR(v) { .type = WTG_VARIABLE, .value = S_(v) }
#define TJ_FN(k, n, ...) { .type = WTG_FUNCTION, .value = S_(n), .hascall = 1, .call = (wtgFunc_t[]){ { .kind = k, .name = S_(n), .enabled = 1, TJ_PARAMS(__VA_ARGS__) } } }
#define TJ_FN0(n) { .type = WTG_FUNCTION, .value = S_(n), .hascall = 1, .call = (wtgFunc_t[]){ { .kind = WTG_CALL, .name = S_(n), .enabled = 1 } } }
#define TJ_F(k, g, n, ...) { .kind = k, .group = g, .name = S_(n), .enabled = 1, __VA_ARGS__ }
#define TJ_F0(k, g, n) { .kind = k, .group = g, .name = S_(n), .enabled = 1 }
#define TJ_INT(a, op, b) TJ_F(WTG_CONDITION, 0, "OperatorCompareInteger", TJ_PARAMS(a, TJ_PRE(op), b))

/* GetPlayersMatching's filter of a player whose slot is not empty, and a unit's: alive and a Footman. */
#define TJ_SLOT TJ_FN(WTG_CONDITION, "OperatorComparePlayerSlotStatus", TJ_FN(WTG_CALL, "GetPlayerSlotState", TJ_FN0("GetFilterPlayer")), TJ_PRE("OperatorNotEqualENE"), TJ_PRE("PlayerSlotStateEmpty"))
#define TJ_ALIVE TJ_FN(WTG_CONDITION, "OperatorCompareBoolean", TJ_FN(WTG_CALL, "IsUnitAliveBJ", TJ_FN0("GetFilterUnit")), TJ_PRE("OperatorEqualENE"), TJ_STR("true"))
#define TJ_FOOT TJ_FN(WTG_CONDITION, "OperatorCompareUnitCode", TJ_FN(WTG_CALL, "GetUnitTypeId", TJ_FN0("GetFilterUnit")), TJ_PRE("OperatorEqualENE"), TJ_STR("hfoo"))
#define TJ_KILLDEST TJ_F(WTG_ACTION, 0, "KillDestructable", TJ_PARAMS(TJ_FN0("GetEnumDestructable")))

static wtgVar_t tj_vars[] = {
    { S_("Round"), S_("integer"), 1, 0, 1, 0, S_("") },
    { S_("Index"), S_("integer"), 1, 0, 1, 0, S_("") },
};

/* Version 7: an or block of a comparison and an and block, GetBooleanAnd, the blocks with their filters, an if and an
 * IfThenElse inside a ForForceMultiple, a disabled block (its functions are not written, its number is kept), the
 * Enum blocks inside and after a loop, a sum, a loop over a variable, and a plain action holding a function, as the
 * files keep the functions of a block whose function was changed to another: World Editor writes the functions nested
 * out of it, not its statement. */
static wtgFunc_t tj_tft_funcs[] = {
    TJ_F(WTG_EVENT, 0, "TriggerRegisterTimerEventSingle", TJ_PARAMS(TJ_STR("0.50"))),
    TJ_F(WTG_CONDITION, 0, "OrMultiple", TJ_SUBS(TJ_INT(TJ_VAR("Round"), "OperatorGreater", TJ_STR("3")),
        TJ_F(WTG_CONDITION, 0, "AndMultiple", TJ_SUBS(TJ_INT(TJ_VAR("Round"), "OperatorEqual", TJ_STR("0")),
            TJ_INT(TJ_FN0("GetForLoopIndexA"), "OperatorGreater", TJ_STR("1")))))),
    TJ_F(WTG_CONDITION, 0, "GetBooleanAnd", TJ_PARAMS(
        TJ_FN(WTG_CONDITION, "OperatorCompareInteger", TJ_VAR("Round"), TJ_PRE("OperatorGreater"), TJ_STR("0")),
        TJ_FN(WTG_CONDITION, "OperatorCompareInteger", TJ_FN(WTG_CALL, "OperatorInt", TJ_VAR("Round"), TJ_PRE("OperatorAdd"), TJ_STR("1")), TJ_PRE("OperatorGreater"), TJ_STR("2")))),
    TJ_F(WTG_ACTION, 0, "ForForceMultiple", TJ_PARAMS(TJ_FN(WTG_CALL, "GetPlayersMatching", TJ_SLOT)), TJ_SUBS(
        TJ_F(WTG_ACTION, 0, "IfThenElseMultiple", TJ_SUBS(
            TJ_F(WTG_ACTION, 1, "DisplayTextToForce", TJ_PARAMS(TJ_FN0("GetPlayersAll"), TJ_STR("TRIGSTR_007"))),
            TJ_INT(TJ_VAR("Round"), "OperatorEqual", TJ_STR("1")),
            TJ_F0(WTG_ACTION, 2, "ReturnAction"))),
        TJ_F(WTG_ACTION, 0, "IfThenElse", TJ_PARAMS(
            TJ_FN(WTG_CONDITION, "OperatorCompareInteger", TJ_VAR("Round"), TJ_PRE("OperatorGreater"), TJ_STR("1")),
            TJ_FN(WTG_ACTION, "CustomVictoryBJ", TJ_FN0("GetEnumPlayer"), TJ_STR("true"), TJ_STR("false")),
            { .type = WTG_FUNCTION, .value = S_("DoNothing"), .hascall = 1, .call = (wtgFunc_t[]){ TJ_F0(WTG_ACTION, 0, "DoNothing") } })))),
    TJ_F(WTG_ACTION, 0, "ForGroupMultiple", TJ_PARAMS(TJ_FN(WTG_CALL, "GetUnitsInRectMatching", TJ_FN0("GetPlayableMapRect"),
        TJ_FN(WTG_CONDITION, "GetBooleanAnd", TJ_ALIVE, TJ_FOOT))), TJ_SUBS(TJ_F(WTG_ACTION, 0, "KillUnit", TJ_PARAMS(TJ_FN0("GetEnumUnit"))))),
    TJ_F(WTG_ACTION, 0, "ForGroup", TJ_PARAMS(TJ_FN(WTG_CALL, "GetUnitsOfTypeIdAll", TJ_STR("hfoo")),
        TJ_FN(WTG_ACTION, "SetUnitInvulnerable", TJ_FN0("GetEnumUnit"), TJ_STR("true")))),
    { .kind = WTG_ACTION, .name = S_("ForForceMultiple"), .enabled = 0, TJ_PARAMS(TJ_FN(WTG_CALL, "GetPlayersMatching", TJ_SLOT)), TJ_SUBS(TJ_F0(WTG_ACTION, 0, "DoNothing")) },
    TJ_F(WTG_ACTION, 0, "ForLoopAMultiple", TJ_PARAMS(TJ_STR("1"), TJ_STR("3")), TJ_SUBS(
        TJ_F(WTG_ACTION, 0, "EnumDestructablesInCircleBJMultiple", TJ_PARAMS(TJ_STR("256.00"), TJ_FN(WTG_CALL, "GetRectCenter", TJ_FN0("GetPlayableMapRect"))), TJ_SUBS(TJ_KILLDEST)))),
    TJ_F(WTG_ACTION, 0, "EnumItemsInRectBJMultiple", TJ_PARAMS(TJ_FN0("GetPlayableMapRect")), TJ_SUBS(TJ_F(WTG_ACTION, 0, "RemoveItem", TJ_PARAMS(TJ_FN0("GetEnumItem"))))),
    TJ_F(WTG_ACTION, 0, "EnumDestructablesInRectAllMultiple", TJ_PARAMS(TJ_FN0("GetPlayableMapRect")), TJ_SUBS(TJ_KILLDEST)),
    TJ_F(WTG_ACTION, 0, "ForLoopVarMultiple", TJ_PARAMS(TJ_VAR("Index"), TJ_STR("1"), TJ_VAR("Round")), TJ_SUBS(
        TJ_F(WTG_ACTION, 0, "SetVariable", TJ_PARAMS(TJ_VAR("Round"), TJ_FN(WTG_CALL, "OperatorInt", TJ_VAR("Round"), TJ_PRE("OperatorAdd"), TJ_VAR("Index")))))),
    TJ_F(WTG_ACTION, 0, "DoNothing", TJ_SUBS(TJ_F(WTG_ACTION, 0, "ForGroup", TJ_PARAMS(TJ_FN(WTG_CALL, "GetUnitsOfTypeIdAll", TJ_STR("hfoo")),
        TJ_FN(WTG_ACTION, "KillUnit", TJ_FN0("GetEnumUnit")))))),
};

/* Version 4, without lists: GetBooleanOr, an IfThenElse whose then is a ForForce with a filter and a code parameter,
 * a ForLoopA whose body is an EnumDestructablesInRectAll, a ForGroup, an event added by an action, and two strings
 * joined. */
static wtgFunc_t tj_roc_funcs[] = {
    TJ_F(WTG_EVENT, 0, "TriggerRegisterTimerEventSingle", TJ_PARAMS(TJ_STR("2.00"))),
    TJ_F(WTG_CONDITION, 0, "GetBooleanOr", TJ_PARAMS(
        TJ_FN(WTG_CONDITION, "OperatorCompareInteger", TJ_VAR("Round"), TJ_PRE("OperatorGreater"), TJ_STR("1")),
        TJ_FN(WTG_CONDITION, "OperatorCompareInteger", TJ_VAR("Round"), TJ_PRE("OperatorEqual"), TJ_STR("0")))),
    TJ_F(WTG_ACTION, 0, "IfThenElse", TJ_PARAMS(
        TJ_FN(WTG_CONDITION, "OperatorCompareInteger", TJ_VAR("Round"), TJ_PRE("OperatorEqual"), TJ_STR("2")),
        TJ_FN(WTG_ACTION, "ForForce", TJ_FN(WTG_CALL, "GetPlayersMatching", TJ_SLOT), TJ_FN(WTG_ACTION, "CustomVictoryBJ", TJ_FN0("GetEnumPlayer"), TJ_STR("true"), TJ_STR("true"))),
        { .type = WTG_FUNCTION, .value = S_("DoNothing"), .hascall = 1, .call = (wtgFunc_t[]){ TJ_F0(WTG_ACTION, 0, "DoNothing") } })),
    TJ_F(WTG_ACTION, 0, "ForLoopA", TJ_PARAMS(TJ_STR("1"), TJ_STR("2"), TJ_FN(WTG_ACTION, "EnumDestructablesInRectAll", TJ_FN0("GetPlayableMapRect"),
        TJ_FN(WTG_ACTION, "KillDestructable", TJ_FN0("GetEnumDestructable"))))),
    TJ_F(WTG_ACTION, 0, "ForGroup", TJ_PARAMS(TJ_FN(WTG_CALL, "GetUnitsOfTypeIdAll", TJ_STR("hfoo")), TJ_FN(WTG_ACTION, "KillUnit", TJ_FN0("GetEnumUnit")))),
    TJ_F(WTG_ACTION, 0, "AddTriggerEvent", TJ_PARAMS(TJ_FN0("GetTriggeringTrigger"), TJ_FN(WTG_EVENT, "TriggerRegisterTimerEventSingle", TJ_STR("5.00")))),
    TJ_F(WTG_ACTION, 0, "DisplayTextToForce", TJ_PARAMS(TJ_FN0("GetPlayersAll"), TJ_FN(WTG_CALL, "OperatorString", TJ_STR("Round"), TJ_STR(" over")))),
};

/* What World Editor 1.29.2 writes for the two triggers. */
static char const tj_tft_text[] =
    "//===========================================================================\n"
    "// Trigger: Round Start\n"
    "//===========================================================================\n"
    "function Trig_Round_Start_Func002Func002C takes nothing returns boolean\n"
    "    if ( not ( udg_Round == 0 ) ) then\n"
    "        return false\n"
    "    endif\n"
    "    if ( not ( GetForLoopIndexA() > 1 ) ) then\n"
    "        return false\n"
    "    endif\n"
    "    return true\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func002C takes nothing returns boolean\n"
    "    if ( ( udg_Round > 3 ) ) then\n"
    "        return true\n"
    "    endif\n"
    "    if ( Trig_Round_Start_Func002Func002C() ) then\n"
    "        return true\n"
    "    endif\n"
    "    return false\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func003001 takes nothing returns boolean\n"
    "    return ( udg_Round > 0 )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func003002 takes nothing returns boolean\n"
    "    return ( ( udg_Round + 1 ) > 2 )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Conditions takes nothing returns boolean\n"
    "    if ( not Trig_Round_Start_Func002C() ) then\n"
    "        return false\n"
    "    endif\n"
    "    if ( not GetBooleanAnd( Trig_Round_Start_Func003001(), Trig_Round_Start_Func003002() ) ) then\n"
    "        return false\n"
    "    endif\n"
    "    return true\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func004001001 takes nothing returns boolean\n"
    "    return ( GetPlayerSlotState(GetFilterPlayer()) != PLAYER_SLOT_STATE_EMPTY )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func004Func001C takes nothing returns boolean\n"
    "    if ( not ( udg_Round == 1 ) ) then\n"
    "        return false\n"
    "    endif\n"
    "    return true\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func004Func002001 takes nothing returns boolean\n"
    "    return ( udg_Round > 1 )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func004A takes nothing returns nothing\n"
    "    if ( Trig_Round_Start_Func004Func001C() ) then\n"
    "        call DisplayTextToForce( GetPlayersAll(), \"TRIGSTR_007\" )\n"
    "    else\n"
    "        return\n"
    "    endif\n"
    "    if ( Trig_Round_Start_Func004Func002001() ) then\n"
    "        call CustomVictoryBJ( GetEnumPlayer(), true, false )\n"
    "    else\n"
    "        call DoNothing(  )\n"
    "    endif\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func005001002001 takes nothing returns boolean\n"
    "    return ( IsUnitAliveBJ(GetFilterUnit()) == true )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func005001002002 takes nothing returns boolean\n"
    "    return ( GetUnitTypeId(GetFilterUnit()) == 'hfoo' )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func005001002 takes nothing returns boolean\n"
    "    return GetBooleanAnd( Trig_Round_Start_Func005001002001(), Trig_Round_Start_Func005001002002() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func005A takes nothing returns nothing\n"
    "    call KillUnit( GetEnumUnit() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func006002 takes nothing returns nothing\n"
    "    call SetUnitInvulnerable( GetEnumUnit(), true )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func008Func001A takes nothing returns nothing\n"
    "    call KillDestructable( GetEnumDestructable() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func009A takes nothing returns nothing\n"
    "    call RemoveItem( GetEnumItem() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func010A takes nothing returns nothing\n"
    "    call KillDestructable( GetEnumDestructable() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Func012Func001002 takes nothing returns nothing\n"
    "    call KillUnit( GetEnumUnit() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Round_Start_Actions takes nothing returns nothing\n"
    "    call ForForce( GetPlayersMatching(Condition(function Trig_Round_Start_Func004001001)), "
    "function Trig_Round_Start_Func004A )\n"
    "    call ForGroupBJ( GetUnitsInRectMatching(GetPlayableMapRect(), Condition(function Trig_Round_Start_Func005001002)), "
    "function Trig_Round_Start_Func005A )\n"
    "    call ForGroupBJ( GetUnitsOfTypeIdAll('hfoo'), function Trig_Round_Start_Func006002 )\n"
    "    set bj_forLoopAIndex = 1\n"
    "    set bj_forLoopAIndexEnd = 3\n"
    "    loop\n"
    "        exitwhen bj_forLoopAIndex > bj_forLoopAIndexEnd\n"
    "        call EnumDestructablesInCircleTest( 256.00, GetRectCenter(GetPlayableMapRect()), "
    "function Trig_Round_Start_Func008Func001A )\n"
    "        set bj_forLoopAIndex = bj_forLoopAIndex + 1\n"
    "    endloop\n"
    "    call EnumItemsInRectBJ( GetPlayableMapRect(), function Trig_Round_Start_Func009A )\n"
    "    call EnumDestructablesInRectAll( GetPlayableMapRect(), function Trig_Round_Start_Func010A )\n"
    "    set udg_Index = 1\n"
    "    loop\n"
    "        exitwhen udg_Index > udg_Round\n"
    "        set udg_Round = ( udg_Round + udg_Index )\n"
    "        set udg_Index = udg_Index + 1\n"
    "    endloop\n"
    "    call DoNothing(  )\n"
    "endfunction\n"
    "\n"
    "//===========================================================================\n"
    "function InitTrig_Round_Start takes nothing returns nothing\n"
    "    set gg_trg_Round_Start = CreateTrigger(  )\n"
    "    call TriggerRegisterTimerEventSingle( gg_trg_Round_Start, 0.50 )\n"
    "    call TriggerAddCondition( gg_trg_Round_Start, Condition( function Trig_Round_Start_Conditions ) )\n"
    "    call TriggerAddAction( gg_trg_Round_Start, function Trig_Round_Start_Actions )\n"
    "endfunction\n"
    "\n";

static char const tj_roc_text[] =
    "//===========================================================================\n"
    "// Trigger: Old Rules\n"
    "//===========================================================================\n"
    "function Trig_Old_Rules_Func002001 takes nothing returns boolean\n"
    "    return ( udg_Round > 1 )\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Func002002 takes nothing returns boolean\n"
    "    return ( udg_Round == 0 )\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Conditions takes nothing returns boolean\n"
    "    if ( not GetBooleanOr( Trig_Old_Rules_Func002001(), Trig_Old_Rules_Func002002() ) ) then\n"
    "        return false\n"
    "    endif\n"
    "    return true\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Func003001 takes nothing returns boolean\n"
    "    return ( udg_Round == 2 )\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Func003002001001 takes nothing returns boolean\n"
    "    return ( GetPlayerSlotState(GetFilterPlayer()) != PLAYER_SLOT_STATE_EMPTY )\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Func003002002 takes nothing returns nothing\n"
    "    call CustomVictoryBJ( GetEnumPlayer(), true, true )\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Func004003002 takes nothing returns nothing\n"
    "    call KillDestructable( GetEnumDestructable() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Func005002 takes nothing returns nothing\n"
    "    call KillUnit( GetEnumUnit() )\n"
    "endfunction\n"
    "\n"
    "function Trig_Old_Rules_Actions takes nothing returns nothing\n"
    "    if ( Trig_Old_Rules_Func003001() ) then\n"
    "        call ForForce( GetPlayersMatching(Condition(function Trig_Old_Rules_Func003002001001)), "
    "function Trig_Old_Rules_Func003002002 )\n"
    "    else\n"
    "        call DoNothing(  )\n"
    "    endif\n"
    "    set bj_forLoopAIndex = 1\n"
    "    set bj_forLoopAIndexEnd = 2\n"
    "    loop\n"
    "        exitwhen bj_forLoopAIndex > bj_forLoopAIndexEnd\n"
    "        call EnumDestructablesInRectAll( GetPlayableMapRect(), function Trig_Old_Rules_Func004003002 )\n"
    "        set bj_forLoopAIndex = bj_forLoopAIndex + 1\n"
    "    endloop\n"
    "    call ForGroupBJ( GetUnitsOfTypeIdAll('hfoo'), function Trig_Old_Rules_Func005002 )\n"
    "    call TriggerRegisterTimerEventSingle( GetTriggeringTrigger(), 5.00 )\n"
    "    call DisplayTextToForce( GetPlayersAll(), ( \"Round\" + \" over\" ) )\n"
    "endfunction\n"
    "\n"
    "//===========================================================================\n"
    "function InitTrig_Old_Rules takes nothing returns nothing\n"
    "    set gg_trg_Old_Rules = CreateTrigger(  )\n"
    "    call TriggerRegisterTimerEventSingle( gg_trg_Old_Rules, 2.00 )\n"
    "    call TriggerAddCondition( gg_trg_Old_Rules, Condition( function Trig_Old_Rules_Conditions ) )\n"
    "    call TriggerAddAction( gg_trg_Old_Rules, function Trig_Old_Rules_Actions )\n"
    "endfunction\n"
    "\n";

static struct {
    uint32_t version;
    cstring_t name, text;
    wtgFunc_t *funcs;
    uint32_t count;
} const tj_editions[] = {
    { WTG_ROC, "Old Rules", tj_roc_text, tj_roc_funcs, sizeof(tj_roc_funcs) / sizeof(tj_roc_funcs[0]) },
    { WTG_TFT, "Round Start", tj_tft_text, tj_tft_funcs, sizeof(tj_tft_funcs) / sizeof(tj_tft_funcs[0]) },
};

/* The edition's triggers: its one trigger and the two variables. The records are the test's own storage. */
static w3Triggers_t TJ_Model(uint32_t e, wtgTrigger_t *g) {
    bool const tft = tj_editions[e].version >= WTG_TFT;
    *g = (wtgTrigger_t){ .name = S_(tj_editions[e].name), .desc = S_(""), .enabled = 1, .funcs = tj_editions[e].funcs, .funcs_count = tj_editions[e].count };
    return (w3Triggers_t){ .magic = WTG_MAGIC, .version = tj_editions[e].version, .sub = tft ? WTG_TFT_SUB : WTG_ROC_SUB, .wct = tft,
                           .vars = tj_vars, .vars_count = 2, .triggers = g, .triggers_count = 1 };
}

/* The trigger's section as W3_JassTrigger writes it, compared whole with World Editor's; on a difference the first
 * line the two part at is printed. */
static void TJ_Check(w3Triggers_t const *t, stbIniCache_t const *data, cstring_t want) {
    w3JassWhole_t const w = { .triggers = t, .trigdata = data };
    w3Text_t out = { 0 };
    W3_JassTrigger(&w, &t->triggers[0], "\n", &out);
    T_NOT_NULL(out.text);
    if (!out.text) return;
    T_STREQ(out.text, want);
    size_t i = 0, line = 0;
    for (; out.text[i] && out.text[i] == want[i]; i++) if (out.text[i] == '\n') line = i + 1;
    if (out.text[i] != want[i])
        printf("    made: %.*s\n    want: %.*s\n", (int)strcspn(out.text + line, "\n"), out.text + line, (int)strcspn(want + line, "\n"), want + line);
    W3_TextFree(&out);
}

TEST(editor_jassgen_callbacks, nested_functions_take_world_editors_names_order_and_text) {
    char *text = strdup(tj_data), why[200];
    stbIniCache_t data = { 0 };
    T_ASSERT(text && Stb_IniCacheLoadBuffer(&data, text));
    FOR_LOOP(e, 2) {
        wtgTrigger_t g;
        w3Triggers_t const t = TJ_Model(e, &g);
        why[0] = '\0';
        T_ASSERT(W3_JassTriggersFit(&t, &data, why, sizeof(why)));
        T_STREQ(why, "");
        TJ_Check(&t, &data, tj_editions[e].text);
        /* through the trigger files and their reader: the same text from what a saved map holds */
        w3Triggers_t back = { 0 };
        w3Bytes_t wtg = { 0 }, wct = { 0 };
        T_ASSERT(W3_WriteTriggers(&t, &wtg, &wct));
        T_ASSERT(W3_ReadTriggers(wtg, wct, &data, &back, why, sizeof(why)));
        T_EQ(ARRAY_COUNT(back.triggers), 1u);
        if (ARRAY_COUNT(back.triggers) == 1) TJ_Check(&back, &data, tj_editions[e].text);
        W3_FreeTriggers(&back), free(wtg.bytes), free(wct.bytes);
    }
    Stb_IniCacheFree(&data), free(text);
}

/* A form World Editor writes that is not known here: WaitForCondition's boolexpr, a code parameter without its
 * action, a filter nested in an array's index. */
static wtgFunc_t tj_wait[] = { TJ_F(WTG_ACTION, 0, "WaitForCondition", TJ_PARAMS(TJ_FN(WTG_CONDITION, "OperatorCompareInteger", TJ_VAR("Round"), TJ_PRE("OperatorEqual"), TJ_STR("1")), TJ_STR("1.00"))) };
static wtgFunc_t tj_bare[] = { TJ_F(WTG_ACTION, 0, "ForForce", TJ_PARAMS(TJ_FN0("GetPlayersAll"), { .type = WTG_FUNCTION, .value = S_("DoNothing") })) };
static wtgParam_t tj_idx = TJ_FN(WTG_CALL, "GetPlayersMatching", TJ_SLOT);
static wtgFunc_t tj_index[] = { TJ_F(WTG_ACTION, 0, "SetVariable", TJ_PARAMS({ .type = WTG_VARIABLE, .value = S_("Round"), .array = 1, .index = &tj_idx }, TJ_STR("1"))) };

/* Each is refused with the function's name and the reason, and the map keeps its script. */
TEST(editor_jassgen_callbacks, a_callback_without_a_known_form_is_refused_with_the_reason) {
    static struct {
        wtgFunc_t *funcs;
        cstring_t why;
    } const cases[] = {
        { tj_wait, "trigger Old Rules's WaitForCondition takes a boolexpr World Editor writes in a form not known here" },
        { tj_bare, "trigger Old Rules's ForForce lacks the function of a callback" },
        { tj_index, "trigger Old Rules's GetPlayersMatching nests a function in an array index" },
    };
    char *text = strdup(tj_data), why[200];
    stbIniCache_t data = { 0 };
    T_ASSERT(text && Stb_IniCacheLoadBuffer(&data, text));
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        wtgTrigger_t g;
        w3Triggers_t t = TJ_Model(0, &g);
        g.funcs = cases[i].funcs, g.funcs_count = 1, why[0] = '\0';
        T_ASSERT(!W3_JassTriggersFit(&t, &data, why, sizeof(why)));
        T_STREQ(why, cases[i].why);
    }
    Stb_IniCacheFree(&data), free(text);
}
