// PROBE (issue #1538): near targets for missile-flight.j, whose 150 rows hit at the damage point for the Firelord
// (launchY 100) and the Archer (launchY 62) while the Dark Ranger and the Priestess (launch 0,0) flew 150/900 s.
// Same scenes: an Archer at 100, 125, 175, 200 and 250, a Firelord at 175, 200 and 250.
// Run: tools/oww.py parity tools/parity/probes/missile-flight-near.j --record
// globals
//     unit array mf_shooter
//     unit array mf_foe
//     string array mf_name
//     real array mf_distance
//     timer mf_clock = null
//     trigger mf_hit = null
// endglobals

function Mf_Time takes nothing returns string
    return I2S(R2I(TimerGetElapsed(mf_clock) * 100.0 + 0.5))
endfunction

function Mf_OnSwing takes nothing returns nothing
    local unit u = GetTriggerUnit()
    if GetUnitTypeId(u) == 'hfoo' then
        call Preload("PROBE " + mf_name[GetUnitUserData(u)] + " swing " + Mf_Time())
    endif
    set u = null
endfunction

function Mf_OnHit takes nothing returns nothing
    call Preload("PROBE " + mf_name[GetUnitUserData(GetTriggerUnit())] + " hit " + Mf_Time())
endfunction

function Mf_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 7
        call RemoveUnit(mf_shooter[i])
        call RemoveUnit(mf_foe[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("missile-flight-near.txt")
endfunction

function Mf_Go takes nothing returns nothing
    local integer i = 0
    local trigger t = CreateTrigger()
    set mf_hit = CreateTrigger()
    call TriggerAddAction(mf_hit, function Mf_OnHit)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Mf_OnSwing)
    call TimerStart(mf_clock, 1000.0, false, null)
    loop
        exitwhen i > 7
        set mf_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', GetUnitX(mf_shooter[i]) + mf_distance[i], GetUnitY(mf_shooter[i]), 180.0)
        call SetUnitUserData(mf_foe[i], i)
        call PauseUnit(mf_foe[i], true)
        call TriggerRegisterUnitEvent(mf_hit, mf_foe[i], EVENT_UNIT_DAMAGED)
        call IssueTargetOrder(mf_shooter[i], "attack", mf_foe[i])
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 5.0, false, function Mf_End)
endfunction

function Mf_Row takes integer i, integer id, string name, real distance returns nothing
    local real y = -3480.0 + 200.0 * i
    set mf_shooter[i] = CreateUnit(Player(0), id, -3700.0, y, 0.0)
    set mf_distance[i] = distance
    set mf_name[i] = name + "@" + I2S(R2I(distance))
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set mf_clock = CreateTimer()
    call Mf_Row(0, 'earc', "archer", 100.0)
    call Mf_Row(1, 'earc', "archer", 125.0)
    call Mf_Row(2, 'earc', "archer", 175.0)
    call Mf_Row(3, 'earc', "archer", 200.0)
    call Mf_Row(4, 'earc', "archer", 250.0)
    call Mf_Row(5, 'Nfir', "firelord", 175.0)
    call Mf_Row(6, 'Nfir', "firelord", 200.0)
    call Mf_Row(7, 'Nfir', "firelord", 250.0)
    call TimerStart(CreateTimer(), 1.0, false, function Mf_Go)
endfunction
