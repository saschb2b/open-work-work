// Which spells a computer's unit uses for a crowd, for itself and to call help (#584, #3255, #1247;
// docs/games/warcraft-3/ai-spell-rules.md). The rooms of ai-spell-rules.j on a flat map whose Player 1 is a computer without a
// script: a Paladin with one spell and full mana, one to three Footmen that strike it, or two that stand 500 away. Row `cast
// SIDE ROOM` lists the spells that took effect in the room and at whom, row `time SIDE ROOM` when, in seconds since the round
// began. A player gives one order at a target a second, so a round holds one room whose spell has a target.
// ai-spell-crowds-creeps.j does the same for Neutral Hostile. 1.29.2 ended with an error when both ran in one game.
// Run: tools/oww.py parity ai-spell-crowds --ensure --timeout 500 --stock MAP
// (a flat map of 64 tiles whose Player 1 is a computer)
//
// globals
//     timer asc_clock = null
//     unit array asc_h
//     string array asc_name
//     string array asc_what
//     string array asc_when
//     unit array asc_held
//     real array asc_life
//     integer asc_holds = 0
//     integer asc_n = 0
//     integer asc_round = 0
//     integer asc_side = 1
//     real asc_x = 0.0
//     real asc_y = 0.0
// endglobals

function ASC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ASC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ASC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ai-spell-crowds.txt")
endfunction

function ASC_Id takes integer id returns string
    local string all = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
    local string s = ""
    local integer i = 0
    local integer c
    loop
        exitwhen i >= 4
        set c = ModuloInteger(id, 256)
        set id = id / 256
        if c >= 97 then
            set s = SubString(all, c - 71, c - 70) + s
        elseif c >= 65 then
            set s = SubString(all, c - 65, c - 64) + s
        else
            set s = SubString(all, c + 4, c + 5) + s
        endif
        set i = i + 1
    endloop
    return s
endfunction

function ASC_Side takes nothing returns string
    if asc_side == 1 then
        return "computer "
    endif
    return "creep "
endfunction

function ASC_Cast takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local unit t = GetSpellTargetUnit()
    local string s = ASC_Id(GetSpellAbilityId())
    local integer i = 0
    if t != null then
        set s = s + "-" + ASC_Id(GetUnitTypeId(t))
    endif
    loop
        exitwhen i >= asc_n
        if u == asc_h[i] then
            set asc_what[i] = asc_what[i] + " " + s
            set asc_when[i] = asc_when[i] + " " + R2S(TimerGetElapsed(asc_clock))
        endif
        set i = i + 1
    endloop
endfunction

function ASC_Hold takes unit u, real life returns nothing
    set asc_held[asc_holds] = u
    set asc_life[asc_holds] = life
    set asc_holds = asc_holds + 1
    call SetUnitState(u, UNIT_STATE_LIFE, life)
endfunction

function ASC_Open takes string name, integer id, integer spell returns nothing
    set asc_name[asc_n] = name
    set asc_what[asc_n] = ""
    set asc_when[asc_n] = ""
    set asc_x = -1900.0 + 1900.0 * asc_n
    set asc_y = 0.0
    set asc_h[asc_n] = CreateUnit(Player(asc_side), id, asc_x, asc_y, 0.0)
    if spell != 0 then
        call UnitAddAbility(asc_h[asc_n], spell)
    endif
    call SetUnitState(asc_h[asc_n], UNIT_STATE_MANA, GetUnitState(asc_h[asc_n], UNIT_STATE_MAX_MANA))
    set asc_n = asc_n + 1
endfunction

function ASC_Foe takes integer id, real dx, real dy, unit victim returns unit
    local unit u = CreateUnit(Player(0), id, asc_x + dx, asc_y + dy, 180.0)
    call IssueTargetOrder(u, "attack", victim)
    return u
endfunction

function ASC_Friend takes real dx returns unit
    return CreateUnit(Player(asc_side), 'hfoo', asc_x + dx, asc_y, 0.0)
endfunction

function ASC_On takes string name, integer spell, integer foe returns unit
    call ASC_Open(name, 'Hpal', spell)
    return ASC_Foe(foe, 100.0, 0.0, asc_h[asc_n - 1])
endfunction

function ASC_Near takes string name, integer spell, integer foe returns unit
    call ASC_Open(name, 'Hpal', spell)
    return ASC_Foe(foe, 290.0, 0.0, ASC_Friend(200.0))
endfunction

function ASC_Three takes string name, integer spell returns nothing
    call ASC_On(name, spell, 'hfoo')
    call ASC_Foe('hfoo', 70.0, 60.0, asc_h[asc_n - 1])
    call ASC_Foe('hfoo', 70.0, -60.0, asc_h[asc_n - 1])
endfunction

function ASC_Stands takes string name, integer spell, integer foe, real away returns nothing
    call ASC_Open(name, 'Hpal', spell)
    call PauseUnit(CreateUnit(Player(0), foe, asc_x + away, asc_y, 180.0), true)
endfunction

function ASC_Pair takes string name, integer spell returns nothing
    call ASC_On(name, spell, 'hfoo')
    call ASC_Foe('hfoo', 70.0, 60.0, asc_h[asc_n - 1])
endfunction

function ASC_One takes nothing returns boolean
    if asc_round == 1 then
        call ASC_Three("fork-three", 'ANfl')
        call ASC_Three("howl-three", 'ANht')
        call ASC_Three("fan-three", 'AEfk')
    elseif asc_round == 2 then
        call ASC_Hold(ASC_On("cyclone-footman-420", 'Acyc', 'hfoo'), 420.0)
        call ASC_Pair("howl-two", 'ANht')
        call ASC_Pair("fan-two", 'AEfk')
    elseif asc_round == 3 then
        call ASC_Hold(ASC_On("charm-footman-420", 'ANch', 'hfoo'), 420.0)
        call ASC_On("water-one", 'AHwe', 'hfoo')
        call ASC_Three("water-three", 'AHwe')
    elseif asc_round == 4 then
        call ASC_Stands("cyclone-stands-500", 'Acyc', 'hfoo', 500.0)
        call ASC_On("water-half", 'AHwe', 'hfoo')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
        call ASC_On("image-full", 'AOmi', 'hfoo')
    elseif asc_round == 5 then
        call ASC_Three("flame-three", 'AHfs')
        call ASC_On("avatar-full", 'AHav', 'hfoo')
        call ASC_On("avatar-half", 'AHav', 'hfoo')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
    elseif asc_round == 6 then
        call ASC_On("flame-one", 'AHfs', 'hfoo')
        call ASC_On("shield-full", 'AHds', 'hfoo')
        call ASC_On("shield-half", 'AHds', 'hfoo')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
    elseif asc_round == 7 then
        call ASC_Stands("blizzard-two", 'AHbz', 'hfoo', 500.0)
        call PauseUnit(CreateUnit(Player(0), 'hfoo', asc_x + 500.0, 80.0, 180.0), true)
        call ASC_On("walk-full", 'AOwk', 'hfoo')
        call ASC_On("walk-190", 'AOwk', 'hfoo')
        call ASC_Hold(asc_h[asc_n - 1], 190.0)
    elseif asc_round == 8 then
        call ASC_Stands("blizzard-one", 'AHbz', 'hfoo', 500.0)
        call ASC_On("immolation-one", 'AEim', 'hfoo')
        call ASC_Three("immolation-three", 'AEim')
    else
        return false
    endif
    return true
endfunction

function ASC_Two takes nothing returns boolean
    if asc_round == 9 then
        call ASC_Three("swarm-three", 'AUcs')
        call ASC_Three("starfall-three", 'AEsf')
        call ASC_Three("locust-three", 'AUls')
    elseif asc_round == 10 then
        call ASC_Three("impale-three", 'AUim')
        call ASC_Three("clap-three", 'AHtc')
        call ASC_Pair("clap-two-half", 'AHtc')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
    elseif asc_round == 11 then
        call ASC_Three("rockets-three", 'ANcs')
        call ASC_On("shift-full", 'AEme', 'hfoo')
        call ASC_On("shift-half", 'AEme', 'hfoo')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
    elseif asc_round == 12 then
        call ASC_On("devour-footman", 'Adev', 'hfoo')
        call ASC_On("wolves-one", 'AOsf', 'hfoo')
        call ASC_Pair("wolves-two", 'AOsf')
    elseif asc_round == 13 then
        call ASC_Three("breath-three", 'ANbf')
        call ASC_On("image-half", 'AOmi', 'hfoo')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
        call ASC_Three("whirl-three", 'AOww')
    elseif asc_round == 14 then
        call ASC_Hold(ASC_On("transmute-600", 'ANtm', 'hkni'), 700.0)
        call ASC_Three("stampede-three", 'ANst')
        call ASC_Three("roar-three", 'Aroa')
    elseif asc_round == 15 then
        call ASC_Stands("rain-two", 'ANrf', 'hfoo', 500.0)
        call PauseUnit(CreateUnit(Player(0), 'hfoo', asc_x + 500.0, 80.0, 180.0), true)
        call ASC_On("bear-half", 'ANsg', 'hfoo')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
        call ASC_Pair("stomp-two-half", 'AOws')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
    elseif asc_round == 16 then
        call ASC_Stands("rockets-stand-500", 'ANcs', 'hfoo', 500.0)
        call PauseUnit(CreateUnit(Player(0), 'hfoo', asc_x + 500.0, 80.0, 180.0), true)
        call ASC_Pair("rockets-two", 'ANcs')
        call ASC_Pair("swarm-two-half", 'AUcs')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
    elseif asc_round == 17 then
        call ASC_On("whirl-one", 'AOww', 'hfoo')
        call ASC_Three("whirl-three-half", 'AOww')
        call ASC_Hold(asc_h[asc_n - 1], 300.0)
    else
        return false
    endif
    return true
endfunction

function ASC_Tick takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= asc_holds
        call SetUnitState(asc_held[i], UNIT_STATE_LIFE, asc_life[i])
        set i = i + 1
    endloop
endfunction

function ASC_Fell takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function ASC_Next takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i >= asc_n
        if asc_what[i] == "" then
            set asc_what[i] = " none"
        endif
        call Preload("PROBE cast " + ASC_Side() + asc_name[i] + asc_what[i])
        call Preload("PROBE time " + ASC_Side() + asc_name[i] + asc_when[i])
        set i = i + 1
    endloop
    set asc_n = 0
    set asc_holds = 0
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ASC_Clear)
    call DestroyGroup(g)
    call EnumDestructablesInRect(bj_mapInitialPlayableArea, null, function ASC_Fell)
    set asc_round = asc_round + 1
    call CreateUnit(Player(1), 'hcas', 3000.0, 3000.0, 270.0)
    call TimerStart(asc_clock, 1000.0, false, null)
    if not ASC_One() and not ASC_Two() then
        call ASC_End()
        return
    endif
    call TimerStart(CreateTimer(), 4.5, false, function ASC_Next)
endfunction

function ASC_Learn takes player p returns nothing
    call SetPlayerTechResearched(p, 'Rhst', 2)
    call SetPlayerTechResearched(p, 'Rune', 2)
    call SetPlayerTechResearched(p, 'Roen', 1)
    call SetPlayerTechResearched(p, 'Redt', 2)
endfunction

function ASC_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set asc_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function ASC_Cast)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call ASC_Learn(Player(1))
    call ASC_Learn(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TimerStart(CreateTimer(), 0.1, true, function ASC_Tick)
    call Preload("PROBE sides ally=" + ASC_B(GetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE)) + " computer=" + ASC_B(GetPlayerController(Player(1)) == MAP_CONTROL_COMPUTER))
    call ASC_Next()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ASC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ASC_Run)
endfunction
