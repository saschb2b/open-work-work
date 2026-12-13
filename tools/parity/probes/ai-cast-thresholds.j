//===========================================================================
// PROBE (issue #584): the thresholds of 1.29.2's creep casters (Neutral Hostile, no AI script anywhere) for the
// engine's guesses AI_CAST_AREA_UNITS, AI_CAST_HEAL_MISSING and AI_CAST_SAVE_LIFE. Nine scenes near the map's
// middle, 40 s each, every unit removed between them: stomp1 and stomp2 (a Tauren Chieftain with War Stomp against
// one and two Footmen), fs1 and fs2 (a Blood Mage with Flame Strike against one and two), heal, rejuv and wave (a
// Paladin's Holy Light, a Druid of the Claw's Rejuvenation, a Shadow Hunter's Healing Wave while it fights one
// Footman, beside a paused Footman of its side whose life is set 5% lower every 3 s from 95%), shield and windwalk
// (a Paladin's Divine Shield and a Blademaster's Wind Walk against six Footmen). Enemy Footmen of the one-unit
// scenes have 1500 life so the fight lasts. Logs every Neutral Hostile spell effect with the life of caster and
// target and every order other than attack, move, smart and stop.
// Splice into (2)PlunderIsle.w3m's war3map.j with these globals, call Probe_Start from main, write it back with
// `build/bin/maptool -script MAP -data War3.mpq -data War3x.mpq -j PROBE.j -save OUT.w3m` and play it in 1.29.2.
// The results (2026-12-13) are in docs/games/warcraft-3/ai-spell-casting.md, "Thresholds measured in 1.29.2".
//
// globals
//         timer probe_clock = null
//         string array probe_lines
//         integer probe_n = 0
//         string probe_file = "cast584.txt"
//         string probe_scene = "start"
//         integer probe_step = 0
//         real probe_x = 0.0
//         real probe_y = 0.0
//         group probe_units = CreateGroup()
//         unit probe_friend = null
//         real probe_frac = 1.0
// endglobals
//===========================================================================
function Probe_Flush takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= probe_n
        call Preload(probe_lines[i])
        set i = i + 1
    endloop
    call PreloadGenEnd(probe_file)
endfunction

function Probe_Log takes string s returns nothing
    if probe_n < 8000 then
        set probe_lines[probe_n] = "PROBE t=" + R2S(TimerGetElapsed(probe_clock)) + " scene=" + probe_scene + " " + s
        set probe_n = probe_n + 1
    endif
endfunction

function Probe_Alive takes nothing returns boolean
    return GetWidgetLife(GetFilterUnit()) > 0.405 and not IsUnitType(GetFilterUnit(), UNIT_TYPE_STRUCTURE)
endfunction

function Probe_Count takes real x, real y, player p returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsInRange(g, x, y, 400.0, Condition(function Probe_Alive))
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        if GetOwningPlayer(u) == p then
            set n = n + 1
        endif
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    return n
endfunction

function Probe_Life takes unit u returns string
    return I2S(R2I(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE))) + "%"
endfunction

function Probe_Cast takes nothing returns nothing
    local unit c = GetTriggerUnit()
    local unit t = GetSpellTargetUnit()
    local string tn = "-"
    if t != null then
        set tn = GetUnitName(t) + "(" + GetPlayerName(GetOwningPlayer(t)) + "," + Probe_Life(t) + ")"
    endif
    call Probe_Log("cast " + GetUnitName(c) + " life=" + Probe_Life(c) + " spell=" + GetObjectName(GetSpellAbilityId()) + " target=" + tn + " own=" + I2S(Probe_Count(GetUnitX(c), GetUnitY(c), Player(PLAYER_NEUTRAL_AGGRESSIVE))) + " enemy=" + I2S(Probe_Count(GetUnitX(c), GetUnitY(c), Player(0))))
endfunction

function Probe_Order takes nothing returns nothing
    local string o = OrderId2String(GetIssuedOrderId())
    local unit c = GetTriggerUnit()
    if o == "attack" or o == "move" or o == "smart" or o == "stop" then
        return
    endif
    if o == null then
        set o = "#" + I2S(GetIssuedOrderId())
    endif
    call Probe_Log("order " + GetUnitName(c) + " life=" + Probe_Life(c) + " order=" + o)
endfunction

function Probe_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Add takes player p, integer id, real x, real y, real life returns unit
    local unit u = CreateUnit(p, id, x, y, 0.0)
    if life > 1.0 then
        call BlzSetUnitMaxHP(u, R2I(life))
        call SetWidgetLife(u, life)
    elseif life > 0.0 then
        call SetWidgetLife(u, GetUnitState(u, UNIT_STATE_MAX_LIFE) * life)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    call GroupAddUnit(probe_units, u)
    return u
endfunction

function Probe_Row takes player p, integer id, integer n, real x, real y, real life returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call Probe_Add(p, id, x, y + 70.0 * I2R(i) - 35.0 * I2R(n - 1), life)
        set i = i + 1
    endloop
endfunction

function Probe_Corpses takes integer id, integer n, real x, real y returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call KillUnit(Probe_Add(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y + 70.0 * I2R(i), 0.0))
        set i = i + 1
    endloop
endfunction

function Probe_Hero takes integer id, real x, real y, integer a, integer b returns unit
    local unit u = Probe_Add(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y, 0.0)
    call SetHeroLevel(u, 10, false)
    if a != 0 then
        call SelectHeroSkill(u, a)
    endif
    if b != 0 then
        call SelectHeroSkill(u, b)
        call SelectHeroSkill(u, b)
        call SelectHeroSkill(u, b)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    return u
endfunction

function Probe_Step takes nothing returns nothing
    if probe_friend != null and probe_frac > 0.2 then
        set probe_frac = probe_frac - 0.05
        call SetWidgetLife(probe_friend, GetUnitState(probe_friend, UNIT_STATE_MAX_LIFE) * probe_frac)
        call Probe_Log("step friend life=" + Probe_Life(probe_friend))
    endif
endfunction

function Probe_Healee takes nothing returns nothing
    set probe_friend = Probe_Add(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', probe_x - 450.0, probe_y + 300.0, 0.0)
    call PauseUnit(probe_friend, true)
    set probe_frac = 1.0
    call Probe_Step()
endfunction

function Probe_NextScene takes nothing returns nothing
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local real x = probe_x
    local real y = probe_y
    local unit u
    call ForGroup(probe_units, function Probe_Clear)
    call GroupClear(probe_units)
    set probe_friend = null
    set probe_step = probe_step + 1
    if probe_step == 1 then
        set probe_scene = "stomp1"
        call Probe_Hero('Otch', x - 150.0, y, 0, 'AOws')
        call Probe_Row(Player(0), 'hfoo', 1, x, y, 1500.0)
    elseif probe_step == 2 then
        set probe_scene = "stomp2"
        call Probe_Hero('Otch', x - 150.0, y, 0, 'AOws')
        call Probe_Row(Player(0), 'hfoo', 2, x, y, 1500.0)
    elseif probe_step == 3 then
        set probe_scene = "fs1"
        call Probe_Hero('Hblm', x - 400.0, y, 0, 'AHfs')
        call Probe_Row(Player(0), 'hfoo', 1, x, y, 1500.0)
    elseif probe_step == 4 then
        set probe_scene = "fs2"
        call Probe_Hero('Hblm', x - 400.0, y, 0, 'AHfs')
        call Probe_Row(Player(0), 'hfoo', 2, x, y, 1500.0)
    elseif probe_step == 5 then
        set probe_scene = "heal"
        call Probe_Hero('Hpal', x - 150.0, y, 0, 'AHhb')
        call Probe_Row(Player(0), 'hfoo', 1, x, y, 1500.0)
        call Probe_Healee()
    elseif probe_step == 6 then
        set probe_scene = "rejuv"
        call Probe_Add(n, 'edoc', x - 150.0, y, 0.0)
        call Probe_Row(Player(0), 'hfoo', 1, x, y, 1500.0)
        call Probe_Healee()
    elseif probe_step == 7 then
        set probe_scene = "wave"
        call Probe_Hero('Oshd', x - 150.0, y, 0, 'AOhw')
        call Probe_Row(Player(0), 'hfoo', 1, x, y, 1500.0)
        call Probe_Healee()
    elseif probe_step == 8 then
        set probe_scene = "shield"
        call Probe_Hero('Hpal', x - 300.0, y, 0, 'AHds')
        call Probe_Row(Player(0), 'hfoo', 6, x, y, 0.0)
    elseif probe_step == 9 then
        set probe_scene = "windwalk"
        call Probe_Hero('Obla', x - 300.0, y, 0, 'AOwk')
        call Probe_Row(Player(0), 'hfoo', 6, x, y, 0.0)
    else
        set probe_scene = "done"
        call Probe_Flush()
        return
    endif
    call Probe_Log("start x=" + I2S(R2I(x)) + " y=" + I2S(R2I(y)))
    call TimerStart(CreateTimer(), 40.0, false, function Probe_NextScene)
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local location s
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call SetPlayerTechResearched(n, 'Redc', 1)
    set s = GetStartLocationLoc(GetPlayerStartLocation(Player(PLAYER_NEUTRAL_AGGRESSIVE)))
    set probe_x = GetLocationX(s) * 0.7
    set probe_y = GetLocationY(s) * 0.7
    call Probe_Event(n, EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_Order)
    call TimerStart(CreateTimer(), 20.0, false, function Probe_NextScene)
    call TimerStart(CreateTimer(), 3.0, true, function Probe_Step)
    call TimerStart(CreateTimer(), 10.0, true, function Probe_Flush)
endfunction

