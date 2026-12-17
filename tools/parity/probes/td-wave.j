// Flat-map controls for #2733, #2737 and #2738. See tower-defense.md for the object edits.
// One run separates stationary attack periods, hidden orders and open-column movement.
globals
    timer clock = null
    unit array walker
    unit hidden = null
    unit ordered = null
    integer tick = 0
endglobals

function Swing takes nothing returns nothing
    local integer i = GetUnitUserData(GetAttacker())
    if i > 0 then
        call Preload("TD swing " + I2S(i) + " " + R2S(TimerGetElapsed(clock)))
    endif
endfunction

function Pair takes integer id, integer i, real y returns unit
    local unit tower = CreateUnit(Player(0), id, -2304., y, 0.)
    local unit target = CreateUnit(Player(1), 'hfoo', -1984., y, 180.)
    call SetUnitUserData(tower, i)
    call PauseUnit(target, true)
    if i == 6 then
        call ShowUnit(tower, false)
    else
        call IssueTargetOrder(tower, "attack", target)
    endif
    call Preload("TD tower " + I2S(i) + " hp " + R2S(GetWidgetLife(tower)) + " acquire " + R2S(GetUnitAcquireRange(tower)))
    return tower
endfunction

function Walk takes integer i, real x, real tx returns nothing
    set walker[i] = CreateUnit(Player(0), 'h005', x, 2000., 270.)
    call IssuePointOrder(walker[i], "move", tx, -592.)
endfunction

function Sample takes nothing returns nothing
    local integer i = 0
    set tick = tick + 1
    if tick == 1 then
        call ShowUnit(ordered, false)
    elseif tick == 5 then
        call ShowUnit(hidden, true)
    endif
    loop
        exitwhen i == 4
        call Preload("TD walk " + I2S(i) + " " + I2S(tick) + " " + R2S(GetUnitX(walker[i])) + " " + R2S(GetUnitY(walker[i])))
        set i = i + 1
    endloop
    if tick == 14 then
        call PreloadGenEnd("td-wave.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Start takes nothing returns nothing
    local trigger tr = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    call TimerStart(clock, 60., false, null)
    call TriggerRegisterAnyUnitEventBJ(tr, EVENT_PLAYER_UNIT_ATTACKED)
    call TriggerAddAction(tr, function Swing)
    call Pair('h000', 1, 2304.)
    call Pair('h001', 2, 1536.)
    call Pair('h002', 3, 768.)
    call Pair('h003', 4, 0.)
    call Pair('h004', 5, -768.)
    set hidden = Pair('hgtw', 6, -1536.)
    set ordered = Pair('hgtw', 7, -2304.)
    call Walk(0, -112., -64.)
    call Walk(1, 144., 64.)
    call Walk(2, 624., 576.)
    call Walk(3, 880., 960.)
    call Preload("TD walker hp " + R2S(GetWidgetLife(walker[0])))
    call TimerStart(CreateTimer(), 0.5, true, function Sample)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call TimerStart(CreateTimer(), 1., false, function Start)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call DefineStartLocation(0, -2048., 0.)
    call DefineStartLocation(1, 2048., 0.)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call InitGenericPlayerSlots()
endfunction
