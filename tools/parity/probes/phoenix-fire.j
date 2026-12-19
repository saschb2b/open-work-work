//===========================================================================
// PROBE (#3113): when Phoenix Fire ('Apxf': 20, then 2 a second for 10 s, 600 around, every 0.5 s) shoots again. Lost Temple
// without its creeps, in the open south-west. Every carrier is disarmed ('Abun'), so each hit but the burn is a feather.
// One scene each 26 s, five at a time 1600 apart:
//   lone     a Phoenix beside one Footman            two      two Phoenixes of one owner beside one Footman
//   pair     a Phoenix beside two Footmen            foot     a Footman with 'Apxf' beside one Footman
//   dispel   as lone, the burn taken off after 4 s   late     as lone, a second Footman comes after 4 s
//   away     as lone, the Footman leaves after 4 s   tower    a Phoenix beside a Scout Tower
//   paused   as lone, the Footman paused             hero     a Phoenix beside a Paladin (HeroDur 7)
// and a Footman with custom forms: a "cannon" burns for 0.01 s as the ones of naval maps do ('XPxa' 25 a second, 'XPxc' 7
// each 0.7 s), "fire" is 'XPxb' (8, then 1 a second for 5 s, each second), "own buff" 'Apxf' beside 'XPxd', a 'XPxb' that
// leaves another buff ('Bslo'), "strong" 'XPxe' (9, then 5 a second for 10 s). In the last five scenes the second carrier
// stands further off, so that its first missile finds the unit burning. Run with --import war3map.w3a=FILE holding the five.
// Rows: scene, then each hit's time after the scene's start and amount, b on the second target, 2 by the second carrier.
// globals
//     unit array pf_target
//     unit array pf_second
//     unit array pf_bird
//     string array pf_log
//     string array pf_name
//     timer pf_clock = null
//     integer pf_wave = 0
//     trigger pf_hits = null
// endglobals
//===========================================================================
function PF_Hit takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = 0
    local real t = TimerGetElapsed(pf_clock)
    loop
        exitwhen i > 4 or u == pf_target[i] or u == pf_second[i]
        set i = i + 1
    endloop
    // the zeros before a hit, and what a bird of the wave before left in the air
    if GetEventDamage() == 0.0 or GetEventDamageSource() == null then
        set u = null
        return
    endif
    set pf_log[i] = pf_log[i] + " " + R2SW(t, 1, 1) + ":" + I2S(R2I(GetEventDamage() + 0.01))
    if u == pf_second[i] then
        set pf_log[i] = pf_log[i] + "b"
    endif
    if GetEventDamageSource() == pf_bird[i + 5] then
        set pf_log[i] = pf_log[i] + "2"
    endif
    set u = null
endfunction

function PF_X takes integer i returns real
    return -4800.0 + 1600.0 * I2R(ModuloInteger(i, 3))
endfunction

function PF_Y takes integer i returns real
    return -4600.0 + 1600.0 * I2R(i / 3)
endfunction

function PF_Target takes integer i, integer id, real dy returns unit
    local unit u = CreateUnit(Player(1), id, PF_X(i) + 300.0, PF_Y(i) + dy, 180.0)
    call SetUnitAcquireRange(u, 0.0)
    call UnitAddAbility(u, 'Abun')
    call IssueImmediateOrder(u, "holdposition")
    call TriggerRegisterUnitEvent(pf_hits, u, EVENT_UNIT_DAMAGED)
    return u
endfunction

function PF_Bird takes integer i, integer id, real dy returns unit
    local unit u = CreateUnit(Player(0), id, PF_X(i), PF_Y(i) + dy, 0.0)
    call UnitAddAbility(u, 'Abun')
    call SetUnitInvulnerable(u, true)
    if id == 'hfoo' and i < 5 and pf_wave < 3 then
        call UnitAddAbility(u, 'Apxf')
    endif
    return u
endfunction

function PF_Scene takes integer i, string name, integer bird, integer target returns nothing
    set pf_name[i] = name
    set pf_log[i] = ""
    set pf_target[i] = PF_Target(i, target, 0.0)
    set pf_bird[i] = PF_Bird(i, bird, 0.0)
endfunction

// One carrier of `near` 100 from the target and one of `far` 550 from it, so that the second hit finds the unit burning
function PF_Pair takes integer i, string name, integer near, integer far, integer target returns nothing
    call PF_Scene(i, name, 'hfoo', target)
    call SetUnitX(pf_bird[i], PF_X(i) + 200.0)
    call UnitAddAbility(pf_bird[i], near)
    set pf_bird[i + 5] = PF_Bird(i, 'hfoo', 0.0)
    call SetUnitX(pf_bird[i + 5], PF_X(i) - 250.0)
    call UnitAddAbility(pf_bird[i + 5], far)
endfunction

// The carriers go before the targets do, so that none of their missiles meets the next wave.
function PF_Calm takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 9
        call RemoveUnit(pf_bird[i])
        set pf_bird[i] = null
        set i = i + 1
    endloop
endfunction

function PF_Late takes nothing returns nothing
    if pf_wave >= 3 then
        return
    elseif pf_wave == 1 then
        set pf_second[4] = PF_Target(4, 'hfoo', 100.0)
    else
        call UnitRemoveAbility(pf_target[0], 'Bpxf')
        call SetUnitPosition(pf_target[1], PF_X(5), PF_Y(5))
    endif
endfunction

function PF_Next takes nothing returns nothing
    local integer i = 0
    if pf_wave > 0 then
        loop
            exitwhen i > 4
            call Preload("PROBE " + pf_name[i] + pf_log[i] + " | " + R2SW(GetWidgetLife(pf_target[i]), 1, 0))
            call RemoveUnit(pf_target[i])
            call RemoveUnit(pf_second[i])
            set pf_second[i] = null
            set i = i + 1
        endloop
    endif
    set pf_wave = pf_wave + 1
    if pf_wave > 4 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("phoenix-fire.txt")
        return
    endif
    if pf_hits != null then
        call DestroyTrigger(pf_hits)
    endif
    set pf_hits = CreateTrigger()
    call TriggerAddAction(pf_hits, function PF_Hit)
    call TimerStart(pf_clock, 100.0, false, null)
    if pf_wave == 1 then
        call PF_Scene(0, "lone", 'hphx', 'hfoo')
        call PF_Scene(1, "two", 'hphx', 'hfoo')
        set pf_bird[6] = PF_Bird(1, 'hphx', 150.0)
        call PF_Scene(2, "pair", 'hphx', 'hfoo')
        set pf_second[2] = PF_Target(2, 'hfoo', 100.0)
        call PF_Scene(3, "foot", 'hfoo', 'hfoo')
        call PF_Scene(4, "late", 'hphx', 'hfoo')
    elseif pf_wave == 3 then
        call PF_Scene(0, "cannon", 'hfoo', 'hfoo')
        call UnitAddAbility(pf_bird[0], 'XPxa')
        call PF_Scene(1, "cannon and fire", 'hfoo', 'hfoo')
        call UnitAddAbility(pf_bird[1], 'XPxa')
        call UnitAddAbility(pf_bird[1], 'XPxb')
        call PF_Scene(2, "two cannons", 'hfoo', 'hfoo')
        call UnitAddAbility(pf_bird[2], 'XPxa')
        call UnitAddAbility(pf_bird[2], 'XPxc')
        call PF_Scene(3, "own buff", 'hfoo', 'hfoo')
        call UnitAddAbility(pf_bird[3], 'Apxf')
        call UnitAddAbility(pf_bird[3], 'XPxd')
        call PF_Scene(4, "hero fire", 'hfoo', 'Hpal')
        call UnitAddAbility(pf_bird[4], 'XPxb')
    elseif pf_wave == 4 then
        call PF_Pair(0, "weak then strong", 'XPxb', 'XPxe', 'hfoo')
        call PF_Pair(1, "strong then weak", 'XPxe', 'XPxb', 'hfoo')
        call PF_Pair(2, "fire then cannon", 'XPxb', 'XPxa', 'hfoo')
        call PF_Pair(3, "another buff", 'XPxb', 'XPxd', 'hfoo')
        call PF_Pair(4, "a hero", 'Apxf', 'Abun', 'Hpal')
    else
        call PF_Scene(0, "dispel", 'hphx', 'hfoo')
        call PF_Scene(1, "away", 'hphx', 'hfoo')
        call PF_Scene(2, "tower", 'hphx', 'hwtw')
        call PF_Scene(3, "hero", 'hphx', 'Hpal')
        call PF_Scene(4, "paused", 'hphx', 'hfoo')
        call PauseUnit(pf_target[4], true)
    endif
    call TimerStart(CreateTimer(), 4.0, false, function PF_Late)
    call TimerStart(CreateTimer(), 23.0, false, function PF_Calm)
endfunction

function PF_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function PF_Remove)
    call DestroyGroup(g)
    set pf_clock = CreateTimer()
    call TimerStart(CreateTimer(), 26.0, true, function PF_Next)
endfunction
