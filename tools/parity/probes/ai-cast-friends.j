//===========================================================================
// PROBE (issue #582): how creep casters (Neutral Hostile, no AI script anywhere) treat their own units. Four scenes near player 2's start, 35 s each:
// fs_own (6 own Footmen and 2 enemy ones fighting, a Blood Mage with Flame Strike 500 away), fs_foe (2 own, 6 enemy),
// bz_walk (6 enemy Footmen, an Archmage with Blizzard; 2 s after its first Blizzard the Footmen run away) and
// hl_walk (a Paladin with Holy Light, an own Footman at 30% life 800 away). Logs every cast with the own and enemy
// units within 300 of its target, channel ends, and the Paladin's distance to the Footman.
// Splice into (2)PlunderIsle.w3m's war3map.j with these globals, call Probe_Start from main, write it back with
// `build/bin/maptool -script MAP -data War3.mpq -data War3x.mpq -j PROBE.j -save OUT.w3m` and play it in 1.29.2:
// Preloader writes each PROBE line to cast582b.txt.
// Result (2026-12-13): fs_own no cast in 35 s; fs_foe Flame Strike on own=2 enemy=6, then own=2 enemy=3;
// bz_walk Blizzard (rank 3, 10 waves) at 90.8 s, Footmen ran at 92.8 s, ENDCAST at 96.2 s; hl_walk no heal, no walk.
//
// globals
//         timer probe_clock = null
//         string array probe_lines
//         integer probe_n = 0
//         string probe_file = "cast582b.txt"
//         string probe_scene = "start"
//         integer probe_step = 0
//         real probe_x = 0.0
//         real probe_y = 0.0
//         boolean probe_fled = false
//         group probe_units = CreateGroup()
//         unit probe_healer = null
//         unit probe_patient = null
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
    call GroupEnumUnitsInRange(g, x, y, 300.0, Condition(function Probe_Alive))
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

function Probe_FleeEnum takes nothing returns nothing
    if GetOwningPlayer(GetEnumUnit()) == Player(0) then
        call IssuePointOrder(GetEnumUnit(), "move", probe_x + 1200.0, probe_y + 1200.0)
    endif
endfunction

function Probe_Flee takes nothing returns nothing
    call Probe_Log("footmen_flee")
    call ForGroup(probe_units, function Probe_FleeEnum)
endfunction

function Probe_Cast takes nothing returns nothing
    local unit c = GetTriggerUnit()
    local real x = GetSpellTargetX()
    local real y = GetSpellTargetY()
    if GetSpellTargetUnit() != null then
        set x = GetUnitX(GetSpellTargetUnit())
        set y = GetUnitY(GetSpellTargetUnit())
    endif
    call Probe_Log("cast " + GetUnitName(c) + " spell=" + GetObjectName(GetSpellAbilityId()) + " target=" + GetUnitName(GetSpellTargetUnit()) + " own=" + I2S(Probe_Count(x, y, Player(PLAYER_NEUTRAL_AGGRESSIVE))) + " enemy=" + I2S(Probe_Count(x, y, Player(0))) + " dist=" + I2S(R2I(SquareRoot((x - GetUnitX(c)) * (x - GetUnitX(c)) + (y - GetUnitY(c)) * (y - GetUnitY(c))))))
    if probe_scene == "bz_walk" and not probe_fled then
        set probe_fled = true
        call TimerStart(CreateTimer(), 2.0, false, function Probe_Flee)
    endif
endfunction

function Probe_EndCast takes nothing returns nothing
    local real x = GetSpellTargetX()
    local real y = GetSpellTargetY()
    call Probe_Log("endcast " + GetUnitName(GetTriggerUnit()) + " spell=" + GetObjectName(GetSpellAbilityId()) + " enemy_at_target=" + I2S(Probe_Count(x, y, Player(0))))
endfunction

function Probe_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_NextScene takes nothing returns nothing
    local integer i = 0
    local unit u
    call ForGroup(probe_units, function Probe_Clear)
    call GroupClear(probe_units)
    set probe_step = probe_step + 1
    if probe_step == 1 then
        set probe_scene = "fs_own"
    elseif probe_step == 2 then
        set probe_scene = "fs_foe"
    elseif probe_step == 3 then
        set probe_scene = "bz_walk"
    elseif probe_step == 4 then
        set probe_scene = "hl_walk"
    else
        set probe_scene = "done"
        call Probe_Flush()
        return
    endif
    if probe_step <= 2 then
        loop
            exitwhen i >= 8
            if (probe_step == 1 and i < 6) or (probe_step == 2 and i < 2) then
                set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', probe_x + 40.0 * I2R(i), probe_y, 0.0)
            else
                set u = CreateUnit(Player(0), 'hfoo', probe_x + 40.0 * I2R(i), probe_y + 60.0, 180.0)
            endif
            call GroupAddUnit(probe_units, u)
            set i = i + 1
        endloop
        set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Hblm', probe_x - 500.0, probe_y, 0.0)
        call SetHeroLevel(u, 10, false)
        call SelectHeroSkill(u, 'AHfs')
        call SelectHeroSkill(u, 'AHfs')
        call SelectHeroSkill(u, 'AHfs')
        call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
        call GroupAddUnit(probe_units, u)
    elseif probe_step == 3 then
        set probe_fled = false
        loop
            exitwhen i >= 6
            set u = CreateUnit(Player(0), 'hfoo', probe_x + 40.0 * I2R(i), probe_y, 180.0)
            call SetUnitState(u, UNIT_STATE_LIFE, 2000.0)
            call GroupAddUnit(probe_units, u)
            set i = i + 1
        endloop
        set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Hamg', probe_x - 600.0, probe_y, 0.0)
        call SetHeroLevel(u, 10, false)
        call SelectHeroSkill(u, 'AHbz')
        call SelectHeroSkill(u, 'AHbz')
        call SelectHeroSkill(u, 'AHbz')
        call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
        call GroupAddUnit(probe_units, u)
    else
        set probe_patient = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', probe_x + 800.0, probe_y, 180.0)
        call SetWidgetLife(probe_patient, GetUnitState(probe_patient, UNIT_STATE_MAX_LIFE) * 0.3)
        call GroupAddUnit(probe_units, probe_patient)
        set probe_healer = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Hpal', probe_x, probe_y, 0.0)
        call SetHeroLevel(probe_healer, 5, false)
        call SelectHeroSkill(probe_healer, 'AHhb')
        call SelectHeroSkill(probe_healer, 'AHhb')
        call SetUnitState(probe_healer, UNIT_STATE_MANA, GetUnitState(probe_healer, UNIT_STATE_MAX_MANA))
        call GroupAddUnit(probe_units, probe_healer)
    endif
    call Probe_Log("start x=" + I2S(R2I(probe_x)) + " y=" + I2S(R2I(probe_y)))
    call TimerStart(CreateTimer(), 35.0, false, function Probe_NextScene)
endfunction

function Probe_Sample takes nothing returns nothing
    if probe_scene == "hl_walk" then
        call Probe_Log("healer dist=" + I2S(R2I(SquareRoot((GetUnitX(probe_healer) - GetUnitX(probe_patient)) * (GetUnitX(probe_healer) - GetUnitX(probe_patient)) + (GetUnitY(probe_healer) - GetUnitY(probe_patient)) * (GetUnitY(probe_healer) - GetUnitY(probe_patient))))) + " patient_life=" + I2S(R2I(GetWidgetLife(probe_patient))))
    endif
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local location s
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    set s = GetStartLocationLoc(GetPlayerStartLocation(Player(PLAYER_NEUTRAL_AGGRESSIVE)))
    set probe_x = GetLocationX(s) * 0.7
    set probe_y = GetLocationY(s) * 0.7
    call Probe_Event(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Probe_EndCast)
    call TimerStart(CreateTimer(), 20.0, false, function Probe_NextScene)
    call TimerStart(CreateTimer(), 2.0, true, function Probe_Sample)
    call TimerStart(CreateTimer(), 10.0, true, function Probe_Flush)
endfunction

