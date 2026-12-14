//===========================================================================
// PROBE (issue #1542): does SetUnitFacing set the gameplay facing at once, or does the mover turn it at turnRate?
// A: seven units (Footman, Knight, Peasant, Naga Sea Witch, Priestess of the Moon, Grunt, Ballista) facing east get
// SetUnitFacing 180 at 1.0 s; GetUnitFacing, the drawn facing, is logged every 0.01 s for 0.7 s ("PROBE A <t> <k>
// <facing>"). B: a Naga (Frost Arrows) and a Priestess (Searing Arrows) facing east, a paused Neutral Passive Footman
// 250 west, get SetUnitFacing 180 and their arrow order in the same call; CHANNEL logs "PROBE B <t since order> <k>
// <facing>". An arrow fires in the order call only within 0.2 rad of its target (#1539), so 0.00 says the gameplay
// facing was set at once. C: SetUnitFacingTimed 180 over 1.0 s, logged like A as "PROBE C" (#1568). Writes
// setfacing.txt at 6 s. Pack it as it is into a flat map maptool -newmap made; the results are in
// docs/games/warcraft-3/unit-facing.md.
//===========================================================================
globals
    unit array au
    unit array bu
    unit array bt
    unit array cu
    string array bo
    real tb = 0.0
    integer na = 0
    integer nb = 0
    integer nc = 0
    integer ticks = 0
    timer clock = null
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function SampleA takes nothing returns nothing
    local integer i = 0
    set ticks = ticks + 1
    loop
        exitwhen i >= na
        call Log("A " + R2S(ticks * 0.01) + " " + I2S(i) + " " + R2S(GetUnitFacing(au[i])))
        set i = i + 1
    endloop
    if ticks >= 70 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function StartA takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= na
        call SetUnitFacing(au[i], 180.0)
        call Log("A 0.00 " + I2S(i) + " " + R2S(GetUnitFacing(au[i])))
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.01, true, function SampleA)
endfunction

function Chan takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= nb
        if GetTriggerUnit() == bu[i] then
            call Log("B " + R2S(TimerGetElapsed(clock) - tb) + " " + I2S(i) + " " + R2S(GetUnitFacing(bu[i])))
            call IssueImmediateOrder(bu[i], "stop")
        endif
        set i = i + 1
    endloop
endfunction

function StartB takes nothing returns nothing
    local integer i = 0
    set tb = TimerGetElapsed(clock)
    loop
        exitwhen i >= nb
        call SetUnitFacing(bu[i], 180.0)
        if not IssueTargetOrder(bu[i], bo[i], bt[i]) then
            call Log("B refused " + I2S(i))
        endif
        set i = i + 1
    endloop
endfunction

function SampleC takes nothing returns nothing
    local integer i = 0
    set ticks = ticks + 1
    loop
        exitwhen i >= nc
        call Log("C " + R2S(ticks * 0.01) + " " + I2S(i) + " " + R2S(GetUnitFacing(cu[i])))
        set i = i + 1
    endloop
    if ticks >= 130 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function StartC takes nothing returns nothing
    local integer i = 0
    set ticks = 0
    loop
        exitwhen i >= nc
        call SetUnitFacingTimed(cu[i], 180.0, 1.0)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.01, true, function SampleC)
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("setfacing.txt")
endfunction

function AddA takes integer id returns nothing
    set au[na] = CreateUnit(Player(0), id, -1600. + 400. * na, 1600., 0)
    set na = na + 1
endfunction

function AddB takes integer id, integer abil, string o returns nothing
    set bu[nb] = CreateUnit(Player(0), id, -1200. + 800. * nb, 0., 0)
    call SelectHeroSkill(bu[nb], abil)
    call SetUnitState(bu[nb], UNIT_STATE_MANA, 500.0)
    set bo[nb] = o
    set bt[nb] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', GetUnitX(bu[nb]) - 250.0, 0., 0)
    call PauseUnit(bt[nb], true)
    set nb = nb + 1
endfunction

function AddC takes integer id returns nothing
    set cu[nc] = CreateUnit(Player(0), id, -1600. + 400. * nc, -1600., 0)
    set nc = nc + 1
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call AddA('hfoo')
    call AddA('hkni')
    call AddA('hpea')
    call AddA('Nngs')
    call AddA('Emoo')
    call AddA('ogru')
    call AddA('ebal')
    call AddB('Nngs', 'ANfa', "coldarrowstarg")
    call AddB('Emoo', 'AHfa', "flamingarrowstarg")
    call AddC('hfoo')
    call AddC('Nngs')
    call AddC('hpea')
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(t, function Chan)
    call TimerStart(CreateTimer(), 1.0, false, function StartA)
    call TimerStart(CreateTimer(), 2.005, false, function StartB)
    call TimerStart(CreateTimer(), 3.0, false, function StartC)
    call TimerStart(CreateTimer(), 6.0, false, function Done)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
