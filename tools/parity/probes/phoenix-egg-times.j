//===========================================================================
// PROBE: when a Phoenix turns into its egg and back, how the egg itself dies, and what the change does to a buff, a
// pause, a timed life, a walk and an attacker's order. Ten units at once, each far from the others. A row comes when what
// a script reads of a unit changes (its type P, E, F or 0, hidden, dead, paused, order, Inner Fire), with the time.
//
// globals
//     unit array us
//     string array names
//     string array keys
//     unit array hero
//     unit rifle = null
//     string rifleKey = ""
//     unit priest = null
//     trigger listener = null
//     timer clock = null
//     integer beat = 0
//     integer UNITS = 12
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function At takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 0, 2)
endfunction

function T takes unit w returns string
    if GetUnitTypeId(w) == 'hphx' then
        return "P"
    elseif GetUnitTypeId(w) == 'hpxe' then
        return "E"
    elseif GetUnitTypeId(w) == 'hfoo' then
        return "F"
    elseif GetUnitTypeId(w) == 0 then
        return "0"
    endif
    return "?"
endfunction

function Index takes unit w returns integer
    local integer i = 0
    loop
        exitwhen i >= UNITS
        if us[i] == w then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    local integer i = Index(GetTriggerUnit())
    local string s = "?"
    if i >= 0 then
        set s = names[i]
    endif
    set s = "  " + s + " event " + I2S(id) + T(GetTriggerUnit())
    if id >= 38 and id <= 40 then
        set s = s + " order " + I2S(GetIssuedOrderId())
    endif
    if GetKillingUnit() != null then
        set s = s + " by " + GetUnitName(GetKillingUnit())
    endif
    call P(s)
endfunction

function Key takes unit w returns string
    local string s = T(w)
    if IsUnitHidden(w) then
        set s = s + " hidden"
    endif
    if IsUnitType(w, UNIT_TYPE_DEAD) then
        set s = s + " dead"
    endif
    if IsUnitPaused(w) then
        set s = s + " paused"
    endif
    if GetUnitAbilityLevel(w, 'Binf') > 0 then
        set s = s + " Binf"
    endif
    if GetUnitAbilityLevel(w, 'BTLF') > 0 then
        set s = s + " BTLF"
    endif
    return s + " order " + I2S(GetUnitCurrentOrder(w))
endfunction

function Money takes nothing returns string
    return " xp " + I2S(GetHeroXP(hero[0])) + " " + I2S(GetHeroXP(hero[1])) + " gold " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD))
endfunction

function Show takes integer i returns nothing
    local unit w = us[i]
    local string s = At() + " " + names[i] + ": " + keys[i] + " life " + R2SW(GetWidgetLife(w), 0, 1)
    set s = s + " up " + I2S(R2I(GetUnitFlyHeight(w) + 0.5)) + " at " + I2S(R2I(GetUnitX(w))) + " " + I2S(R2I(GetUnitY(w)))
    call P(s + Money())
endfunction

function Beat takes nothing returns nothing
    local integer i = 0
    local string k
    set beat = beat + 1
    loop
        exitwhen i >= UNITS
        set k = Key(us[i])
        if k != keys[i] then
            set keys[i] = k
            call Show(i)
        endif
        set i = i + 1
    endloop
    set k = I2S(GetUnitCurrentOrder(rifle))
    if k != rifleKey then
        set rifleKey = k
        call P(At() + " the Rifleman's order " + k)
    endif
    if beat < 150 and (beat / 5) * 5 == beat and beat > 45 then
        call P(At() + " height " + R2SW(GetUnitFlyHeight(us[0]), 0, 1) + " life " + R2SW(GetWidgetLife(us[0]), 0, 1))
    endif
    if beat > 550 and beat < 720 and (beat / 5) * 5 == beat then
        call P(At() + " height " + R2SW(GetUnitFlyHeight(us[0]), 0, 1) + " life " + R2SW(GetWidgetLife(us[0]), 0, 1))
    endif
endfunction

function New takes integer i, string name, integer id, real x, real y returns nothing
    set us[i] = CreateUnit(Player(15), id, x, y, 90.0)
    set names[i] = name
    call TriggerRegisterDeathEvent(listener, us[i])
    call TriggerRegisterUnitEvent(listener, us[i], EVENT_UNIT_DEATH)
    call TriggerRegisterUnitStateEvent(listener, us[i], UNIT_STATE_LIFE, LESS_THAN, 1.0)
endfunction

function Blow takes unit from, unit to returns nothing
    call UnitDamageTarget(from, to, 100000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)
endfunction

function Half takes nothing returns nothing
    call IssueTargetOrder(priest, "innerfire", us[4])
    call IssueTargetOrder(rifle, "attack", us[10])
    call IssuePointOrder(us[8], "move", -2000.0, 1800.0)
endfunction

function One takes nothing returns nothing
    call P(At() + " kill")
    call KillUnit(us[0])
    call Blow(hero[0], us[2])
    call KillUnit(us[3])
    call KillUnit(us[5])
    call PauseUnit(us[6], true)
    call KillUnit(us[6])
    call KillUnit(us[7])
    call KillUnit(us[8])
    call SetWidgetLife(us[9], 0.0)
    call KillUnit(us[11])
endfunction

function Two takes nothing returns nothing
    call P(At() + " kill the one with Inner Fire and the one shot at")
    call KillUnit(us[4])
    call KillUnit(us[10])
endfunction

function Five takes nothing returns nothing
    call P(At() + " the eggs")
    call Blow(hero[0], us[2])
    call KillUnit(us[3])
    call PauseUnit(us[5], true)
endfunction

function Twenty takes nothing returns nothing
    call P(At() + " unpause")
    call PauseUnit(us[5], false)
    call PauseUnit(us[6], false)
endfunction

function Last takes nothing returns nothing
    call P(At() + " end" + Money())
    call Preload("PROBE done S end")
    call PreloadGenEnd("phoenix-egg-times.txt")
endfunction

function Gone takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Gone)
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    set i = 18
    loop
        exitwhen i > 49
        call TriggerRegisterPlayerUnitEvent(listener, Player(15), ConvertPlayerUnitEvent(i), null)
        set i = i + 1
    endloop
    call SetPlayerState(Player(15), PLAYER_STATE_GIVES_BOUNTY, 1)
    set hero[0] = CreateUnit(Player(0), 'Hpal', 0.0, 300.0, 0.0)
    set hero[1] = CreateUnit(Player(0), 'Hamg', 1500.0, 1500.0, 0.0)
    call PauseUnit(hero[0], true)
    call PauseUnit(hero[1], true)
    set rifle = CreateUnit(Player(0), 'hrif', 1500.0, 1200.0, 0.0)
    call SetUnitInvulnerable(rifle, true)
    set priest = CreateUnit(Player(15), 'hmpr', -1300.0, 0.0, 0.0)
    call New(0, "killed", 'hphx', 600.0, -1200.0)
    call New(1, "its own fire", 'hphx', 0.0, -1200.0)
    call SetWidgetLife(us[1], 40.0)
    call New(2, "a blow", 'hphx', 300.0, 300.0)
    call New(3, "egg killed", 'hphx', -600.0, -1200.0)
    call New(4, "Inner Fire", 'hphx', -1200.0, 200.0)
    call New(5, "egg paused", 'hphx', -1200.0, -1200.0)
    call New(6, "paused", 'hphx', -1200.0, -600.0)
    call New(7, "timed life", 'hphx', -600.0, 900.0)
    call UnitApplyTimedLife(us[7], 'BTLF', 6.0)
    call New(8, "a walking Footman", 'hfoo', -1200.0, 1200.0)
    call UnitAddAbility(us[8], 'Aphx')
    call New(9, "SetWidgetLife", 'hphx', 0.0, 900.0)
    call New(10, "shot at", 'hphx', 1500.0, 900.0)
    call New(11, "exploding", 'hphx', 900.0, 0.0)
    call SetUnitExploded(us[11], true)
    call TimerStart(CreateTimer(), 0.02, true, function Beat)
    call TimerStart(CreateTimer(), 0.50, false, function Half)
    call TimerStart(CreateTimer(), 1.01, false, function One)
    call TimerStart(CreateTimer(), 2.01, false, function Two)
    call TimerStart(CreateTimer(), 5.01, false, function Five)
    call TimerStart(CreateTimer(), 20.01, false, function Twenty)
    call TimerStart(CreateTimer(), 34.0, false, function Last)
endfunction
