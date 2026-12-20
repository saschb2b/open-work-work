// #3245: a building type that has a speed while it is built, upgraded to or training, in 1.29.2. Lost Temple's creeps
// are removed first. Five scenes in a column, 800 apart:
//   built    a Peasant type builds a Footman type marked as a building (no footprint)
//   tower    the same Peasant type builds a Guard Tower type with a speed and its footprint
//   upgrade  a Scout Tower type upgrades to that Guard Tower type
//   train    a Barracks type with a speed trains a Footman
//   walking  the same Barracks type starts training 1 s into a walk
// Each is ordered 300 east ("move") 1 s after the work began and again 7.5 s after it, when all but the training is done.
// "PROBE <scene> S ..." rows: what the order returned, and the place, the order and the type twice a second.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-work.j
// globals
//     unit array mw_u
//     unit array mw_maker
//     string array mw_name
//     integer array mw_from
//     integer mw_n = 0
//     integer mw_tick = 0
//     unit mw_foot = null
// endglobals

function MW_Y takes integer n returns real
    return -2400.0 + 800.0 * n
endfunction

function MW_Ten takes real v returns string
    return I2S(10 * R2I((v + 2005.0) / 10.0) - 2000)
endfunction

function MW_Row takes integer n, string s returns nothing
    call Preload("PROBE " + mw_name[n] + " S " + s)
endfunction

function MW_Type takes integer id, string name returns nothing
endfunction

function MW_Types takes nothing returns nothing
    call MW_Type('h000', "hgtw.umvs=100;umvr=0.3;ubld=4;ureq=")
    call MW_Type('h001', "hwtw.uupt=h000;ubld=4")
    call MW_Type('h002', "hfoo.ubdg=1;ubld=4;ureq=")
    call MW_Type('h003', "hpea.ubui=h002,h000")
    call MW_Type('h004', "hbar.umvs=100;umvr=0.5")
endfunction

function MW_Started takes nothing returns nothing
    local unit u = GetConstructingStructure()
    local integer n = R2I((GetUnitY(u) + 2400.0 + 400.0) / 800.0)
    set mw_u[n] = u
    set mw_from[n] = mw_tick
    call MW_Row(n, "begins at " + MW_Ten(GetUnitX(u)) + "," + MW_Ten(GetUnitY(u) - MW_Y(n)))
endfunction

function MW_Finished takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer n = R2I((GetUnitY(u) + 2400.0 + 400.0) / 800.0)
    call MW_Row(n, "finished t" + I2S(mw_tick - mw_from[n]))
endfunction

function MW_Trained takes nothing returns nothing
    set mw_foot = GetTrainedUnit()
    call MW_Row(R2I((GetUnitY(GetTriggerUnit()) + 2400.0 + 400.0) / 800.0), "trained at " + MW_Ten(GetUnitX(mw_foot) - GetUnitX(GetTriggerUnit())) + "," + MW_Ten(GetUnitY(mw_foot) - GetUnitY(GetTriggerUnit())) + " of it")
endfunction

function MW_Build takes string name, integer id returns nothing
    set mw_name[mw_n] = name
    set mw_maker[mw_n] = CreateUnit(Player(0), 'h003', -200.0, MW_Y(mw_n), 0.0)
    call MW_Row(mw_n, "build " + I2S(IntegerTertiaryOp(IssueBuildOrderById(mw_maker[mw_n], id, 0.0, MW_Y(mw_n)), 1, 0)))
    set mw_n = mw_n + 1
endfunction

function MW_Work takes string name, integer id, integer what returns nothing
    set mw_name[mw_n] = name
    set mw_u[mw_n] = CreateUnit(Player(0), id, 0.0, MW_Y(mw_n), 270.0)
    set mw_from[mw_n] = 0
    if name != "walking" then
        call MW_Row(mw_n, "order " + I2S(IntegerTertiaryOp(IssueImmediateOrderById(mw_u[mw_n], what), 1, 0)))
    endif
    set mw_n = mw_n + 1
endfunction

function MW_Tick takes nothing returns nothing
    local integer n = 0
    local integer t
    set mw_tick = mw_tick + 1
    loop
        exitwhen n >= mw_n
        if mw_u[n] != null then
            set t = mw_tick - mw_from[n]
            if n == 4 and t == 20 then
                call MW_Row(n, "order " + I2S(IntegerTertiaryOp(IssueImmediateOrderById(mw_u[n], 'hfoo'), 1, 0)))
            elseif t == 10 or t == 75 then
                call MW_Row(n, "t" + I2S(t) + " takes " + I2S(IntegerTertiaryOp(IssuePointOrder(mw_u[n], "move", GetUnitX(mw_u[n]) + 300.0, GetUnitY(mw_u[n])), 1, 0)))
            endif
            if ModuloInteger(t, 5) == 0 and t <= 110 then
                call MW_Row(n, "t" + I2S(t) + " " + MW_Ten(GetUnitX(mw_u[n])) + "," + MW_Ten(GetUnitY(mw_u[n]) - MW_Y(n)) + " order " + I2S(GetUnitCurrentOrder(mw_u[n])) + " type " + GetObjectName(GetUnitTypeId(mw_u[n])) + " facing " + I2S(R2I(GetUnitFacing(mw_u[n]) + 0.5)))
            endif
        endif
        set n = n + 1
    endloop
    if mw_tick == 260 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("moving-building-work.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MW_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MW_Event takes playerunitevent which, code what returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), which, null)
    call TriggerAddAction(t, what)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function MW_Remove)
    call DestroyGroup(g)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 50)
    call MW_Types()
    call MW_Event(EVENT_PLAYER_UNIT_CONSTRUCT_START, function MW_Started)
    call MW_Event(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function MW_Finished)
    call MW_Event(EVENT_PLAYER_UNIT_UPGRADE_FINISH, function MW_Finished)
    call MW_Event(EVENT_PLAYER_UNIT_TRAIN_FINISH, function MW_Trained)
    call MW_Build("built", 'h002')
    call MW_Build("tower", 'h000')
    call MW_Work("upgrade", 'h001', 'h000')
    call MW_Work("train", 'h004', 'hfoo')
    call MW_Work("walking", 'h004', 'hfoo')
    call TimerStart(CreateTimer(), 0.1, true, function MW_Tick)
endfunction
