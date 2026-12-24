//===========================================================================
// PROBE: which field of Phoenix Morphing (Aphx) sets which time of the turn into the egg and back, and what flags do. Each
// pair is a bird, its egg and their ability with one field changed (phoenix-egg-data.py): stock, Dur 1.5, Altitude
// Adjustment 1.5, Landing Delay 1.5, HeroDur 4, flags 0, Cast 2, a Rifleman as the normal form, flags 1, 2 and 4. All are
// killed at 1.01 s. Beside them an egg a script makes, a Footman with a Priest's Inner Fire, and one that is stunned.
// A row comes when what a script reads of a unit changes (its type b the bird, e the egg, its order, height, buffs).
//
// globals
//     unit array us
//     string array names
//     string array keys
//     unit priest = null
//     unit king = null
//     trigger listener = null
//     timer clock = null
//     integer UNITS = 14
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function At takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 0, 2)
endfunction

function T takes unit w returns string
    local integer id = GetUnitTypeId(w)
    if id == 0 then
        return "0"
    elseif id == 'hfoo' then
        return "Footman"
    elseif id == 'hrif' then
        return "Rifleman"
    elseif id == 'hpxe' or (id >= 'h010' and id <= 'h01f') then
        return "egg"
    elseif id == 'hphx' or (id >= 'h000' and id <= 'h00f') then
        return "bird"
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
    local string s
    if i < 0 then
        return
    endif
    set s = At() + "   " + names[i] + " event " + I2S(id) + " " + T(GetTriggerUnit())
    if id >= 38 and id <= 40 then
        set s = s + " order " + I2S(GetIssuedOrderId())
    endif
    if id >= 275 and id <= 279 then
        set s = s + " spell " + GetAbilityName(GetSpellAbilityId())
    endif
    call P(s)
endfunction

function Key takes unit w returns string
    local string s = T(w)
    if IsUnitType(w, UNIT_TYPE_DEAD) then
        set s = s + " dead"
    endif
    if IsUnitPaused(w) then
        set s = s + " paused"
    endif
    if GetUnitAbilityLevel(w, 'Binf') > 0 then
        set s = s + " Binf"
    endif
    if GetUnitAbilityLevel(w, 'BPSE') > 0 then
        set s = s + " stunned"
    endif
    return s + " order " + I2S(GetUnitCurrentOrder(w)) + " up " + I2S(R2I(GetUnitFlyHeight(w) + 0.5))
endfunction

function Beat takes nothing returns nothing
    local integer i = 0
    local string k
    loop
        exitwhen i >= UNITS
        set k = Key(us[i])
        if k != keys[i] then
            set keys[i] = k
            call P(At() + " " + names[i] + ": " + k + " life " + I2S(R2I(GetWidgetLife(us[i]) + 0.5)))
        endif
        set i = i + 1
    endloop
endfunction

function New takes integer i, string name, integer id, real x, real y returns nothing
    set us[i] = CreateUnit(Player(15), id, x, y, 90.0)
    set names[i] = name
    set keys[i] = ""
    call TriggerRegisterDeathEvent(listener, us[i])
endfunction

function Half takes nothing returns nothing
    if not IssueTargetOrder(priest, "innerfire", us[12]) then
        call P("no Inner Fire")
    endif
    if not IssueTargetOrder(king, "thunderbolt", us[13]) then
        call P("no Storm Bolt")
    endif
endfunction

function One takes nothing returns nothing
    local integer i = 0
    call P(At() + " kill")
    loop
        exitwhen i > 10
        call KillUnit(us[i])
        set i = i + 1
    endloop
endfunction

function Two takes nothing returns nothing
    call P(At() + " kill the Footmen: " + Key(us[12]) + ", " + Key(us[13]))
    call KillUnit(us[12])
    call KillUnit(us[13])
endfunction

function Last takes nothing returns nothing
    call P(At() + " end")
    call Preload("PROBE done S end")
    call PreloadGenEnd("phoenix-egg-data.txt")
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
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    set i = 275
    loop
        exitwhen i > 279
        call TriggerRegisterPlayerUnitEvent(listener, Player(15), ConvertPlayerUnitEvent(i), null)
        set i = i + 1
    endloop
    call SetPlayerTechResearched(Player(15), 'Rhpt', 2)
    set priest = CreateUnit(Player(15), 'hmpr', -1500.0, 900.0, 0.0)
    call SetUnitState(priest, UNIT_STATE_MANA, 200.0)
    set king = CreateUnit(Player(0), 'Hmkg', -300.0, 900.0, 0.0)
    call SelectHeroSkill(king, 'AHtb')
    call New(0, "stock", 'h000', 600.0, -1200.0)
    call New(1, "Dur 1.5", 'h001', 200.0, -1200.0)
    call New(2, "Altitude 1.5", 'h002', -200.0, -1200.0)
    call New(3, "Landing 1.5", 'h003', -600.0, -1200.0)
    call New(4, "HeroDur 4", 'h004', -1000.0, -1200.0)
    call New(5, "flags 0", 'h005', -1400.0, -1200.0)
    call New(6, "Cast 2", 'h006', 600.0, -600.0)
    call New(7, "into a Rifleman", 'h007', 1000.0, -600.0)
    call New(8, "flags 1", 'h008', -1000.0, -600.0)
    call New(9, "flags 2", 'h009', -1400.0, -600.0)
    call New(10, "flags 4", 'h00a', -1400.0, 0.0)
    call New(11, "an egg made", 'hpxe', 1400.0, 900.0)
    call New(12, "with Inner Fire", 'hfoo', -1300.0, 900.0)
    call UnitAddAbility(us[12], 'Aphx')
    call New(13, "stunned", 'hfoo', 0.0, 900.0)
    call UnitAddAbility(us[13], 'Aphx')
    call TimerStart(CreateTimer(), 0.02, true, function Beat)
    call TimerStart(CreateTimer(), 0.50, false, function Half)
    call TimerStart(CreateTimer(), 1.01, false, function One)
    call TimerStart(CreateTimer(), 3.01, false, function Two)
    call TimerStart(CreateTimer(), 20.0, false, function Last)
endfunction
