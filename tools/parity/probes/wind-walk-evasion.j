// Whether a blow out of Wind Walk can miss (#3395): AOwk's DataD is 1 at every rank. Twenty Blademasters with Wind Walk 1
// and a Footman 90 from each. They cast at 5.0 s and are told to strike at 7.0 s, and each swings once a 1.8 s until 14 s.
//   0         the Footman always evades (ACes), and the Blademaster does not cast
//   1         the Footman always evades
//   2         the same, told to strike at 5.1 s, so that his blow lands while he fades
//   3 to 14   a Banshee's Curse on the Blademaster, who misses 33 % then
//   15 to 18  Drunken Haze 3 on him from 4.4 s on for 5 s, 80 %
//   19        nothing of the kind, an ordinary Footman
// Rows: "swing" as an attack starts, "hit" with its damage, each with the Blademaster's BOwk level.
// Run with: python3 tools/oww.py parity wind-walk-evasion
// globals
//     unit array we_walker
//     unit array we_foe
//     unit array we_witch
//     unit we_brewer = null
//     timer we_clock = null
//     integer we_ticks = 0
// endglobals

function WE_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(we_clock), 1, 1) + " " + s)
endfunction

function WE_Doing takes integer i, string what returns nothing
    call WE_Row(I2S(i) + " " + what + " BOwk " + I2S(GetUnitAbilityLevel(we_walker[i], 'BOwk')) + " cursed " + I2S(GetUnitAbilityLevel(we_walker[i], 'Bcrs')) + " drunk " + I2S(GetUnitAbilityLevel(we_walker[i], 'BNdh')))
endfunction

function WE_Swing takes nothing returns nothing
    if GetOwningPlayer(GetAttacker()) == Player(0) then
        call WE_Doing(GetUnitUserData(GetAttacker()), "swing")
    endif
endfunction

function WE_Hit takes nothing returns nothing
    if GetEventDamage() > 0.0 and GetOwningPlayer(GetEventDamageSource()) == Player(0) then
        call WE_Doing(GetUnitUserData(GetTriggerUnit()), "hit " + R2SW(GetEventDamage(), 1, 1))
    endif
endfunction

function WE_Strike takes integer i returns nothing
    call UnitRemoveAbility(we_walker[i], 'Abun')
    call IssueTargetOrder(we_walker[i], "attack", we_foe[i])
endfunction

// Tenths of a second.
function WE_Tick takes nothing returns nothing
    local integer i = 0
    set we_ticks = we_ticks + 1
    if we_ticks == 40 then
        call IssuePointOrder(we_brewer, "drunkenhaze", GetUnitX(we_walker[16]) + 60.0, GetUnitY(we_walker[16]))
    endif
    loop
        exitwhen i == 20
        if we_ticks == 10 and we_witch[i] != null then
            call IssueTargetOrder(we_witch[i], "curse", we_walker[i])
        elseif we_ticks == 50 and i != 0 then
            call IssueImmediateOrder(we_walker[i], "windwalk")
        elseif (we_ticks == 51 and i == 2) or (we_ticks == 70 and i != 2) then
            call WE_Strike(i)
        endif
        set i = i + 1
    endloop
    if we_ticks == 140 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("wind-walk-evasion.txt")
    endif
endfunction

// 'Abun' takes a unit's attack away, so nobody fights but as told.
function WE_Pair takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set we_walker[i] = CreateUnit(Player(0), 'Obla', x, y, 270.0)
    set we_foe[i] = CreateUnit(Player(1), 'hfoo', x, y - 90.0, 90.0)
    call SetHeroLevel(we_walker[i], 5, false)
    call SelectHeroSkill(we_walker[i], 'AOwk')
    call SetUnitState(we_walker[i], UNIT_STATE_MANA, 500.0)
    call BlzSetUnitMaxHP(we_foe[i], 100000)
    call SetUnitState(we_foe[i], UNIT_STATE_LIFE, 100000.0)
    call UnitAddAbility(we_walker[i], 'Abun')
    call UnitAddAbility(we_foe[i], 'Abun')
    call SetUnitUserData(we_walker[i], i)
    call SetUnitUserData(we_foe[i], i)
    if i < 3 then
        call UnitAddAbility(we_foe[i], 'ACes')
    elseif i < 15 then
        set we_witch[i] = CreateUnit(Player(1), 'uban', x, y + 300.0, 270.0)
        call UnitAddAbility(we_witch[i], 'Acrs')
        call SetUnitState(we_witch[i], UNIT_STATE_MANA, 500.0)
        call UnitAddAbility(we_witch[i], 'Abun')
    endif
    call TriggerRegisterUnitEvent(t, we_foe[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function WE_Hit)
endfunction

function WE_Go takes nothing returns nothing
    local integer i = 0
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function WE_Swing)
    loop
        exitwhen i == 20
        if i < 10 then
            call WE_Pair(i, -4300.0 + 420.0 * I2R(i), -2300.0)
        elseif i < 15 then
            call WE_Pair(i, -4300.0 + 420.0 * I2R(i - 10), -3100.0)
        elseif i < 19 then
            call WE_Pair(i, -2000.0 + 110.0 * I2R(i - 15), -3100.0)
        else
            call WE_Pair(i, -900.0, -3100.0)
        endif
        set i = i + 1
    endloop
    set we_brewer = CreateUnit(Player(1), 'Npbm', -1835.0, -2700.0, 270.0)
    call SetHeroLevel(we_brewer, 5, false)
    call SelectHeroSkill(we_brewer, 'ANdh')
    call SelectHeroSkill(we_brewer, 'ANdh')
    call SelectHeroSkill(we_brewer, 'ANdh')
    call SetUnitState(we_brewer, UNIT_STATE_MANA, 500.0)
    call UnitAddAbility(we_brewer, 'Abun')
    set we_clock = CreateTimer()
    call TimerStart(we_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function WE_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function WE_Go)
endfunction
