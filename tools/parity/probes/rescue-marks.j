// PROBE (#3175): which players a unit can be rescued by in 1.29.2 once more than one is marked, and what a "Rescuable"
// player slot does, after rescue-range.j. The map's own units go first. Twelve spots 1800 apart, three seconds a round.
//   row     the round's spot: every event with its rescuer, or nobody
//   filter  what the filter of a registration sees, letting the event pass in the one round and not in the other
//   ally    the alliance settings toward Player(0) the slots begin with
//   level   GetUnitAbilityLevel(u, 'Arsc'): the marked unit has an ability for it
// Run: tools/oww.py parity rescue-marks --ensure --timeout 200
//
// globals
//     timer rma_clock = null
//     timer rma_step = null
//     unit array rma_u
//     unit array rma_r
//     boolean array rma_hit
//     string array rma_name
//     integer rma_round = -1
//     boolean rma_pass = true
//     real rma_x = 0.0
//     real rma_y = 0.0
// endglobals

function Rma_Make takes player p, integer id, integer i, real gap returns unit
    local real x = rma_x + I2R(i - (i / 4) * 4) * 1800.0 + gap
    local real y = rma_y + I2R(i / 4) * 1800.0
    local unit u = CreateUnit(p, id, x, y, 270.0)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    return u
endfunction

function Rma_Unit takes integer i, integer owner, string name returns nothing
    set rma_u[i] = Rma_Make(Player(owner), 'ogru', i, 0.0)
    call SetUnitInvulnerable(rma_u[i], true)
    set rma_name[i] = name
endfunction

function Rma_Mark takes integer i, integer p, boolean on returns nothing
    call SetUnitRescuable(rma_u[i], Player(p), on)
endfunction

function Rma_Come takes integer i, integer p returns nothing
    set rma_r[i] = Rma_Make(Player(p), 'hfoo', i, 90.0)
endfunction

function Rma_First takes nothing returns nothing
    call Rma_Unit(0, 11, "marked 0 1, comes 1")
    call Rma_Mark(0, 0, true)
    call Rma_Mark(0, 1, true)
    call Rma_Come(0, 1)
    call Rma_Unit(1, 11, "marked 1 0, comes 1")
    call Rma_Mark(1, 1, true)
    call Rma_Mark(1, 0, true)
    call Rma_Come(1, 1)
    call Rma_Unit(2, 11, "marked 1 0, comes 0")
    call Rma_Mark(2, 1, true)
    call Rma_Mark(2, 0, true)
    call Rma_Come(2, 0)
    call Rma_Unit(3, 11, "marked 0, off 0, marked 1, comes 1")
    call Rma_Mark(3, 0, true)
    call Rma_Mark(3, 0, false)
    call Rma_Mark(3, 1, true)
    call Rma_Come(3, 1)
    call Rma_Unit(4, 11, "BJ for all, comes 1")
    call MakeUnitRescuableToForceBJ(rma_u[4], true, bj_FORCE_ALL_PLAYERS)
    call Rma_Come(4, 1)
    call Rma_Unit(5, 11, "marked 2 3, comes 3")
    call Rma_Mark(5, 2, true)
    call Rma_Mark(5, 3, true)
    call Rma_Come(5, 3)
    call Rma_Unit(6, 11, "marked 2 3, off 2, comes 3")
    call Rma_Mark(6, 2, true)
    call Rma_Mark(6, 3, true)
    call Rma_Mark(6, 2, false)
    call Rma_Come(6, 3)
    call Rma_Unit(7, 11, "marked 2 3, off 3, comes 2")
    call Rma_Mark(7, 2, true)
    call Rma_Mark(7, 3, true)
    call Rma_Mark(7, 3, false)
    call Rma_Come(7, 2)
    call Rma_Unit(8, 11, "marked 2 3, comes 2")
    call Rma_Mark(8, 2, true)
    call Rma_Mark(8, 3, true)
    call Rma_Come(8, 2)
    call Rma_Unit(9, 11, "off 0 alone")
    call Rma_Mark(9, 0, false)
    call Preload("PROBE level off alone " + I2S(GetUnitAbilityLevel(rma_u[9], 'Arsc')))
    call Rma_Come(9, 0)
    call Rma_Unit(10, 11, "UnitAddAbility, comes 0")
    call UnitAddAbility(rma_u[10], 'Arsc')
    call Preload("PROBE level added " + I2S(GetUnitAbilityLevel(rma_u[10], 'Arsc')))
    call Rma_Come(10, 0)
endfunction

// Marks that come later, and once the player was unmarked.
function Rma_Late takes nothing returns nothing
    call Rma_Mark(0, 1, true)
    call Rma_Mark(1, 0, true)
    call Rma_Mark(2, 0, true)
    call Preload("PROBE level off " + I2S(GetUnitAbilityLevel(rma_u[1], 'Arsc')))
endfunction

function Rma_Again takes nothing returns nothing
    call Rma_Unit(0, 11, "marked 0, 1 s later marked 1, comes 1")
    call Rma_Mark(0, 0, true)
    call Rma_Come(0, 1)
    call Rma_Unit(1, 11, "marked 0, off 0, 1 s later marked 0, comes 0")
    call Rma_Mark(1, 0, true)
    call Rma_Mark(1, 0, false)
    call Rma_Come(1, 0)
    call Rma_Unit(2, 11, "marked 1, off 1, 1 s later marked 0, comes 0")
    call Rma_Mark(2, 1, true)
    call Rma_Mark(2, 1, false)
    call Rma_Come(2, 0)
    call Rma_Unit(3, 11, "marked 0, off 0, marked 0, comes 0")
    call Rma_Mark(3, 0, true)
    call Rma_Mark(3, 0, false)
    call Rma_Mark(3, 0, true)
    call Rma_Come(3, 0)
    call Rma_Unit(4, 11, "off 1, marked 0, comes 0")
    call Rma_Mark(4, 1, false)
    call Rma_Mark(4, 0, true)
    call Rma_Come(4, 0)
    call Rma_Unit(9, 11, "marked 0 and unmarked while he stands there")
    call Rma_Mark(9, 0, true)
    call Rma_Come(9, 0)
    call Rma_Mark(9, 0, false)
    call TimerStart(CreateTimer(), 1.0, false, function Rma_Late)
endfunction

// A slot with the controller and the alliance.
function Rma_Slot takes nothing returns nothing
    call Rma_Unit(0, 10, "slot, comes 0")
    call Preload("PROBE level slot " + I2S(GetUnitAbilityLevel(rma_u[0], 'Arsc')))
    call Rma_Come(0, 0)
    call Rma_Unit(1, 10, "slot, comes 1")
    call Rma_Come(1, 1)
    call Rma_Unit(2, 10, "slot, 410 away")
    set rma_r[2] = Rma_Make(Player(0), 'hfoo', 2, 410.0)
    call PauseUnit(rma_r[2], true)
    call Rma_Unit(3, 10, "slot, 420 away")
    set rma_r[3] = Rma_Make(Player(0), 'hfoo', 3, 420.0)
    call PauseUnit(rma_r[3], true)
    call Rma_Unit(4, 10, "slot, range 200, 300 away")
    call SetUnitRescueRange(rma_u[4], 200.0)
    set rma_r[4] = Rma_Make(Player(0), 'hfoo', 4, 300.0)
    call PauseUnit(rma_r[4], true)
    call Rma_Unit(5, 10, "slot, off for 0")
    call Rma_Mark(5, 0, false)
    call Rma_Come(5, 0)
    call Rma_Unit(6, 10, "slot, marked 1, comes 1")
    call Rma_Mark(6, 1, true)
    call Rma_Come(6, 1)
    call Rma_Unit(7, 10, "slot, marked 1, comes 0")
    call Rma_Mark(7, 1, true)
    call Rma_Come(7, 0)
    call Rma_Unit(8, 11, "given to the slot")
    call SetUnitOwner(rma_u[8], Player(10), true)
    call Preload("PROBE level given " + I2S(GetUnitAbilityLevel(rma_u[8], 'Arsc')))
    call Rma_Come(8, 0)
    call Rma_Unit(9, 10, "slot, given to 11")
    call SetUnitOwner(rma_u[9], Player(11), true)
    call Rma_Come(9, 0)
    set rma_name[10] = "slot, building"
    set rma_u[10] = Rma_Make(Player(10), 'hhou', 10, 0.0)
    call Rma_Come(10, 0)
    set rma_name[11] = "slot, Peasant"
    set rma_u[11] = Rma_Make(Player(10), 'hpea', 11, 0.0)
    call Rma_Come(11, 0)
endfunction

function Rma_Go takes nothing returns nothing
    call PauseUnit(rma_u[6], false)
endfunction

// Slots of more than one rescuer, with one of the two settings, and settings that come after the unit.
function Rma_Slots takes nothing returns nothing
    call SetPlayerAlliance(Player(10), Player(0), ALLIANCE_RESCUABLE, true)
    call SetPlayerAlliance(Player(10), Player(1), ALLIANCE_RESCUABLE, true)
    call SetPlayerAlliance(Player(8), Player(0), ALLIANCE_RESCUABLE, true)
    call Rma_Unit(0, 10, "slot for 0 and 1, comes 0")
    call Rma_Come(0, 0)
    call Rma_Unit(1, 10, "slot for 0 and 1, comes 1")
    call Rma_Come(1, 1)
    call Rma_Unit(2, 8, "alliance alone")
    call Rma_Come(2, 0)
    call Rma_Unit(3, 10, "slot, off 0, comes 1")
    call Rma_Mark(3, 0, false)
    call Rma_Come(3, 1)
    call SetPlayerAlliance(Player(7), Player(1), ALLIANCE_RESCUABLE, true)
    call SetPlayerController(Player(7), MAP_CONTROL_RESCUABLE)
    call Rma_Unit(4, 7, "slot for 1, comes 1")
    call Rma_Come(4, 1)
    call Rma_Unit(5, 7, "slot for 1, marked 0, comes 0")
    call Rma_Mark(5, 0, true)
    call Rma_Come(5, 0)
    call Rma_Unit(6, 10, "slot, paused and back at 1 s")
    call PauseUnit(rma_u[6], true)
    call Rma_Come(6, 0)
    call TimerStart(CreateTimer(), 1.2, false, function Rma_Go)
    call Rma_Unit(7, 9, "made before its alliance")
    call Rma_Come(7, 0)
    call SetPlayerController(Player(9), MAP_CONTROL_RESCUABLE)
    call SetPlayerAlliance(Player(9), Player(0), ALLIANCE_RESCUABLE, true)
    call Rma_Unit(8, 10, "slot, alliance off later")
    call SetPlayerAlliance(Player(10), Player(0), ALLIANCE_RESCUABLE, false)
    call Rma_Come(8, 0)
    call Rma_Unit(9, 10, "slot without alliance")
    call Rma_Come(9, 0)
endfunction

function Rma_Filter takes nothing returns boolean
    call Preload("PROBE filter of " + UnitId2String(GetUnitTypeId(GetFilterUnit())) + ", trigger unit " + UnitId2String(GetUnitTypeId(GetTriggerUnit())) + ", rescuer " + UnitId2String(GetUnitTypeId(GetRescuer())))
    return rma_pass
endfunction

function Rma_Act takes nothing returns nothing
    call Preload("PROBE filtered action, event " + I2S(GetHandleId(GetTriggerEventId())))
endfunction

// Round 4: what a registration's filter sees, true for the first unit and false for the second.
function Rma_Filters takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger u = CreateTrigger()
    call Rma_Unit(0, 11, "filtered")
    call Rma_Mark(0, 0, true)
    call Rma_Come(0, 0)
    call TriggerRegisterPlayerUnitEvent(t, Player(11), EVENT_PLAYER_UNIT_RESCUED, Filter(function Rma_Filter))
    call TriggerAddAction(t, function Rma_Act)
    call TriggerRegisterFilterUnitEvent(u, rma_u[0], EVENT_UNIT_RESCUED, Filter(function Rma_Filter))
    call TriggerAddAction(u, function Rma_Act)
    set t = null
    set u = null
endfunction

function Rma_Rescued takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        if rma_u[i] == GetTriggerUnit() then
            set rma_hit[i] = true
            call Preload("PROBE row " + I2S(rma_round) + " " + I2S(i) + " " + rma_name[i] + ": by p" + I2S(GetPlayerId(GetOwningPlayer(GetRescuer()))) + " at " + R2SW(TimerGetElapsed(rma_clock), 1, 2))
        endif
        set i = i + 1
    endloop
endfunction

function Rma_Next takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        if rma_u[i] != null and not rma_hit[i] then
            call Preload("PROBE row " + I2S(rma_round) + " " + I2S(i) + " " + rma_name[i] + ": nobody")
        endif
        call RemoveUnit(rma_u[i])
        call RemoveUnit(rma_r[i])
        set rma_u[i] = null
        set rma_r[i] = null
        set rma_hit[i] = false
        set i = i + 1
    endloop
    set rma_round = rma_round + 1
    call TimerStart(rma_clock, 1000.0, false, null)
    if rma_round == 0 then
        call Rma_First()
    elseif rma_round == 1 then
        call Rma_Again()
    elseif rma_round == 2 then
        call SetPlayerController(Player(10), MAP_CONTROL_RESCUABLE)
        call SetPlayerAlliance(Player(10), Player(0), ALLIANCE_RESCUABLE, true)
        call Rma_Slot()
    elseif rma_round == 3 then
        call Rma_Slots()
    elseif rma_round < 6 then
        set rma_pass = rma_round == 4
        call Rma_Filters()
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("rescuemarks.txt")
        return
    endif
    call TimerStart(rma_step, 3.0, false, null)
endfunction

function Rma_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Rma_Quiet takes player p, player q returns nothing
    call SetPlayerAlliance(p, q, ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(q, p, ALLIANCE_PASSIVE, true)
endfunction

function Rma_Start takes integer p returns nothing
    call Preload("PROBE ally p" + I2S(p) + " controller " + I2S(GetHandleId(GetPlayerController(Player(p)))) + " slot " + I2S(GetHandleId(GetPlayerSlotState(Player(p)))) + " rescuable to p0 " + I2S(IntegerTertiaryOp(GetPlayerAlliance(Player(p), Player(0), ALLIANCE_RESCUABLE), 1, 0)) + " to p1 " + I2S(IntegerTertiaryOp(GetPlayerAlliance(Player(p), Player(1), ALLIANCE_RESCUABLE), 1, 0)) + " passive " + I2S(IntegerTertiaryOp(GetPlayerAlliance(Player(p), Player(0), ALLIANCE_PASSIVE), 1, 0)) + " back " + I2S(IntegerTertiaryOp(GetPlayerAlliance(Player(0), Player(p), ALLIANCE_RESCUABLE), 1, 0)))
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local integer i = 0
    local integer k = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set rma_clock = CreateTimer()
    set rma_step = CreateTimer()
    set rma_x = GetRectMinX(bj_mapInitialPlayableArea) + 1200.0
    set rma_y = GetRectMinY(bj_mapInitialPlayableArea) + 1200.0
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rma_RemoveOne)
    call DestroyGroup(g)
    call Rma_Start(1)
    call Rma_Start(3)
    call Rma_Start(10)
    call Rma_Start(11)
    loop
        exitwhen i > 11
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_RESCUED, null)
        set k = 0
        loop
            exitwhen k >= i
            call Rma_Quiet(Player(k), Player(i))
            set k = k + 1
        endloop
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Rma_Rescued)
    set t = CreateTrigger()
    call TriggerRegisterTimerExpireEvent(t, rma_step)
    call TriggerAddAction(t, function Rma_Next)
    call Rma_Next()
    set t = null
    set g = null
endfunction
