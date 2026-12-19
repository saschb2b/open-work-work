//===========================================================================
// PROBE (#3083): does a Mortar Team (damage point 1 s, minimum range 250) still fire at a target that is inside its
// minimum range by then? Lost Temple without its creeps, in the open south-west, one scene each 6 s: the Mortar Team of
// Player 0 stands at (-3200, -3000) and is ordered at a paused Footman of Player 1, 500 east. A while after the start of
// the swing the script puts the Footman elsewhere, for one scene it walks there by itself.
// Rows: scene | a swing (A), a hit (H), each with its time and the distance between the two units, and the time the
// Footman was moved (M) | the Mortar Team's steps east in tens and its order each second.
// globals
//     unit mw_unit = null
//     unit mw_aim = null
//     integer mw_at = 0
//     integer mw_sec = 0
//     integer mw_order = -1
//     real mw_to = 0.0
//     real mw_wait = 0.0
//     integer mw_way = 0
//     string mw_name = ""
//     string mw_log = ""
//     string mw_row = ""
//     timer mw_clock = null
//     timer mw_move = null
// endglobals
//===========================================================================
function MW_Note takes string mark returns nothing
    local real dx = GetUnitX(mw_aim) - GetUnitX(mw_unit)
    local real dy = GetUnitY(mw_aim) - GetUnitY(mw_unit)
    set mw_log = mw_log + " " + mark + R2SW(TimerGetElapsed(mw_clock), 1, 2) + "/" + I2S(R2I(SquareRoot(dx * dx + dy * dy)))
endfunction

function MW_Hit takes nothing returns nothing
    if GetEventDamage() > 0.0 then
        call MW_Note("H")
    endif
endfunction

function MW_Moved takes nothing returns nothing
    if mw_way == 1 then
        call SetUnitX(mw_aim, -3200.0 + mw_to)
    elseif mw_way == 2 then
        call SetUnitPosition(mw_aim, -3200.0 + mw_to, -3000.0)
    else
        call PauseUnit(mw_aim, false)
        call IssuePointOrder(mw_aim, "move", -3200.0 + mw_to, -3000.0)
    endif
    call MW_Note("M")
endfunction

function MW_Swing takes nothing returns nothing
    if GetTriggerUnit() == mw_aim then
        call MW_Note("A")
        if mw_way > 0 then
            call TimerStart(mw_move, mw_wait, false, function MW_Moved)
        endif
    endif
endfunction

function MW_Set takes string name, integer way, real wait, real to returns nothing
    local trigger t = CreateTrigger()
    set mw_name = name
    set mw_way = way
    set mw_wait = wait
    set mw_to = to
    set mw_unit = CreateUnit(Player(0), 'hmtm', -3200.0, -3000.0, 0.0)
    set mw_aim = CreateUnit(Player(1), 'hfoo', -2700.0, -3000.0, 180.0)
    call UnitAddAbility(mw_aim, 'Abun')
    call PauseUnit(mw_aim, true)
    call TriggerRegisterUnitEvent(t, mw_aim, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function MW_Hit)
    call IssueTargetOrder(mw_unit, "attack", mw_aim)
    set t = null
endfunction

function MW_Scene takes integer n returns boolean
    if n == 1 then
        call MW_Set("it stays", 0, 0.0, 0.0)
    elseif n == 2 then
        call MW_Set("SetUnitX to 400 after 0.5 s", 1, 0.5, 400.0)
    elseif n == 3 then
        call MW_Set("SetUnitX to 200 after 0.1 s", 1, 0.1, 200.0)
    elseif n == 4 then
        call MW_Set("SetUnitX to 200 after 0.5 s", 1, 0.5, 200.0)
    elseif n == 5 then
        call MW_Set("SetUnitX to 100 after 0.5 s", 1, 0.5, 100.0)
    elseif n == 6 then
        call MW_Set("SetUnitPosition to 200 after 0.5 s", 2, 0.5, 200.0)
    elseif n == 7 then
        call MW_Set("SetUnitX to 200 after 0.9 s", 1, 0.9, 200.0)
    elseif n == 8 then
        call MW_Set("walks to 100 after 0.01 s", 3, 0.01, 100.0)
    elseif n == 9 then
        call MW_Set("SetUnitX to 1600 after 0.5 s", 1, 0.5, 1600.0)
    else
        return false
    endif
    return true
endfunction

function MW_Sample takes nothing returns nothing
    local integer o = GetUnitCurrentOrder(mw_unit)
    set mw_row = mw_row + " " + I2S(R2I((GetUnitX(mw_unit) + 3200.0) / 10.0))
    if o != mw_order then
        set mw_row = mw_row + "/" + I2S(o)
        set mw_order = o
    endif
endfunction

function MW_Second takes nothing returns nothing
    if mw_at > 0 then
        call MW_Sample()
    endif
    set mw_sec = mw_sec + 1
    if mw_at > 0 and mw_sec < 6 then
        return
    endif
    if mw_at > 0 then
        call PauseTimer(mw_move)
        call Preload("PROBE " + mw_name + " |" + mw_log + " |" + mw_row)
        call RemoveUnit(mw_unit)
        call RemoveUnit(mw_aim)
    endif
    set mw_at = mw_at + 1
    set mw_sec = 0
    set mw_order = -1
    set mw_log = ""
    set mw_row = ""
    call TimerStart(mw_clock, 100.0, false, null)
    if not MW_Scene(mw_at) then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("min-windup.txt")
        return
    endif
    call MW_Sample()
endfunction

function MW_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function MW_Swing)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function MW_Remove)
    call DestroyGroup(g)
    set mw_clock = CreateTimer()
    set mw_move = CreateTimer()
    call TimerStart(CreateTimer(), 1.0, true, function MW_Second)
endfunction
