//===========================================================================
// PROBE (#3083): Attack Ground at a place inside the minimum range (250) of a Mortar Team, and at one just outside it.
// Lost Temple without its creeps, in the open south-west, one scene each 8 s: the Mortar Team of Player 0 stands at
// (-3200, -3000) and is ordered at a place east of it, where a paused Footman of Player 1 shows the shots that land.
// Then Attack and Smart at a crate, whose life ends the row.
// Rows: scene, the native's answer | i, p or t with its time for each order the Mortar Team was issued, and H with its
// time for each hit on the Footman | its steps east in tens and its order each second.
// globals
//     unit gn_unit = null
//     unit gn_mark = null
//     destructable gn_crate = null
//     integer gn_at = 0
//     integer gn_sec = 0
//     integer gn_order = -1
//     string gn_name = ""
//     string gn_log = ""
//     string gn_row = ""
//     timer gn_clock = null
// endglobals
//===========================================================================
function GN_Hit takes nothing returns nothing
    if GetEventDamage() > 0.0 then
        set gn_log = gn_log + " H" + R2SW(TimerGetElapsed(gn_clock), 1, 2)
    endif
endfunction

function GN_Issued takes nothing returns nothing
    if GetTriggerUnit() != gn_unit then
        return
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set gn_log = gn_log + " p" + R2SW(TimerGetElapsed(gn_clock), 1, 2)
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set gn_log = gn_log + " t" + R2SW(TimerGetElapsed(gn_clock), 1, 2)
    else
        set gn_log = gn_log + " i" + R2SW(TimerGetElapsed(gn_clock), 1, 2)
    endif
endfunction

function GN_Set takes string name, integer id, real at, string order returns nothing
    local trigger t = CreateTrigger()
    local boolean taken
    set gn_unit = CreateUnit(Player(0), id, -3200.0, -3000.0, 0.0)
    set gn_mark = CreateUnit(Player(1), 'hfoo', -3200.0 + at, -3000.0, 180.0)
    call PauseUnit(gn_mark, true)
    call SetUnitState(gn_mark, UNIT_STATE_LIFE, 420.0)
    call TriggerRegisterUnitEvent(t, gn_mark, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function GN_Hit)
    set taken = IssuePointOrder(gn_unit, order, -3200.0 + at, -3000.0)
    if taken then
        set gn_name = name + " ok"
    else
        set gn_name = name + " no"
    endif
    set t = null
endfunction

function GN_Crate takes string name, real at, string order returns nothing
    local boolean taken
    set gn_unit = CreateUnit(Player(0), 'hmtm', -3200.0, -3000.0, 0.0)
    set gn_crate = CreateDestructable('LTcr', -3200.0 + at, -3000.0, 0.0, 1.0, 0)
    set taken = IssueTargetOrder(gn_unit, order, gn_crate)
    if taken then
        set gn_name = name + " ok"
    else
        set gn_name = name + " no"
    endif
endfunction

function GN_Scene takes integer n returns boolean
    if n == 1 then
        call GN_Set("Mortar, ground at 100", 'hmtm', 100.0, "attackground")
    elseif n == 2 then
        call GN_Set("Mortar, ground at 200", 'hmtm', 200.0, "attackground")
    elseif n == 3 then
        call GN_Set("Mortar, ground at 245", 'hmtm', 245.0, "attackground")
    elseif n == 4 then
        call GN_Set("Mortar, ground at 255", 'hmtm', 255.0, "attackground")
    elseif n == 5 then
        call GN_Set("Mortar, ground at 275", 'hmtm', 275.0, "attackground")
    elseif n == 6 then
        call GN_Set("Mortar, ground at 290", 'hmtm', 290.0, "attackground")
    elseif n == 7 then
        call GN_Set("Mortar, ground at 320", 'hmtm', 320.0, "attackground")
    elseif n == 8 then
        call GN_Set("Demolisher, ground at 100", 'ocat', 100.0, "attackground")
    elseif n == 9 then
        call GN_Set("Meat Wagon, ground at 100", 'umtw', 100.0, "attackground")
    elseif n == 10 then
        call GN_Set("Mortar, ground at 1300", 'hmtm', 1300.0, "attackground")
    elseif n == 11 then
        call GN_Crate("Mortar, a crate at 160", 160.0, "attack")
    elseif n == 12 then
        call GN_Crate("Mortar, a crate at 160, smart", 160.0, "smart")
    elseif n == 13 then
        call GN_Crate("Mortar, a crate at 400", 400.0, "attack")
    else
        return false
    endif
    return true
endfunction

function GN_Sample takes nothing returns nothing
    local integer o = GetUnitCurrentOrder(gn_unit)
    set gn_row = gn_row + " " + I2S(R2I((GetUnitX(gn_unit) + 3200.0) / 10.0))
    if o != gn_order then
        set gn_row = gn_row + "/" + I2S(o)
        set gn_order = o
    endif
endfunction

function GN_Second takes nothing returns nothing
    if gn_at > 0 then
        call GN_Sample()
    endif
    set gn_sec = gn_sec + 1
    if gn_at > 0 and gn_sec < 8 then
        return
    endif
    if gn_at > 0 then
        if gn_crate != null then
            set gn_row = gn_row + " | life " + I2S(R2I(GetDestructableLife(gn_crate)))
            call RemoveDestructable(gn_crate)
            set gn_crate = null
        endif
        call Preload("PROBE " + gn_name + " |" + gn_log + " |" + gn_row)
        call RemoveUnit(gn_unit)
        call RemoveUnit(gn_mark)
    endif
    set gn_at = gn_at + 1
    set gn_sec = 0
    set gn_order = -1
    set gn_log = ""
    set gn_row = ""
    call TimerStart(gn_clock, 100.0, false, null)
    if not GN_Scene(gn_at) then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("ground-near.txt")
        return
    endif
    call GN_Sample()
endfunction

function GN_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function GN_Issued)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function GN_Remove)
    call DestroyGroup(g)
    set gn_clock = CreateTimer()
    call TimerStart(CreateTimer(), 1.0, true, function GN_Second)
endfunction
