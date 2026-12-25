// Which spells a creep uses for a crowd, for itself and to call help (#584, #3255, #1247;
// docs/games/warcraft-3/ai-spell-rules.md). The rooms of ai-spell-rules.j on a flat map whose Player 1 is a computer without a
// script: a Paladin with one spell and full mana, one to three Footmen that strike it, or two that stand 500 away. Row `cast
// SIDE ROOM` lists the spells that took effect in the room and at whom, row `time SIDE ROOM` when, in seconds since the round
// began. A player gives one order at a target a second, so a round holds one room whose spell has a target.
// The computer's own rooms are in ai-spell-crowds.j. 1.29.2 ended with an error when both ran in one game.
// Run: tools/oww.py parity ai-spell-crowds-creeps --ensure --timeout 500 --stock MAP
// (a flat map of 64 tiles whose Player 1 is a computer)
//
// globals
//     timer ase_clock = null
//     unit array ase_h
//     string array ase_name
//     string array ase_what
//     string array ase_when
//     unit array ase_held
//     real array ase_life
//     integer ase_holds = 0
//     integer ase_n = 0
//     integer ase_round = 0
//     integer ase_side = PLAYER_NEUTRAL_AGGRESSIVE
//     real ase_x = 0.0
//     real ase_y = 0.0
// endglobals

function ASE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ASE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ASE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ai-spell-crowds-creeps.txt")
endfunction

function ASE_Id takes integer id returns string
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

function ASE_Side takes nothing returns string
    if ase_side == 1 then
        return "computer "
    endif
    return "creep "
endfunction

function ASE_Cast takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local unit t = GetSpellTargetUnit()
    local string s = ASE_Id(GetSpellAbilityId())
    local integer i = 0
    if t != null then
        set s = s + "-" + ASE_Id(GetUnitTypeId(t))
    endif
    loop
        exitwhen i >= ase_n
        if u == ase_h[i] then
            set ase_what[i] = ase_what[i] + " " + s
            set ase_when[i] = ase_when[i] + " " + R2S(TimerGetElapsed(ase_clock))
        endif
        set i = i + 1
    endloop
endfunction

function ASE_Hold takes unit u, real life returns nothing
    set ase_held[ase_holds] = u
    set ase_life[ase_holds] = life
    set ase_holds = ase_holds + 1
    call SetUnitState(u, UNIT_STATE_LIFE, life)
endfunction

function ASE_Open takes string name, integer id, integer spell returns nothing
    set ase_name[ase_n] = name
    set ase_what[ase_n] = ""
    set ase_when[ase_n] = ""
    set ase_x = -1900.0 + 1900.0 * ase_n
    set ase_y = 0.0
    set ase_h[ase_n] = CreateUnit(Player(ase_side), id, ase_x, ase_y, 0.0)
    if spell != 0 then
        call UnitAddAbility(ase_h[ase_n], spell)
    endif
    call SetUnitState(ase_h[ase_n], UNIT_STATE_MANA, GetUnitState(ase_h[ase_n], UNIT_STATE_MAX_MANA))
    set ase_n = ase_n + 1
endfunction

function ASE_Foe takes integer id, real dx, real dy, unit victim returns unit
    local unit u = CreateUnit(Player(0), id, ase_x + dx, ase_y + dy, 180.0)
    call IssueTargetOrder(u, "attack", victim)
    return u
endfunction

function ASE_Friend takes real dx returns unit
    return CreateUnit(Player(ase_side), 'hfoo', ase_x + dx, ase_y, 0.0)
endfunction

function ASE_On takes string name, integer spell, integer foe returns unit
    call ASE_Open(name, 'Hpal', spell)
    return ASE_Foe(foe, 100.0, 0.0, ase_h[ase_n - 1])
endfunction

function ASE_Near takes string name, integer spell, integer foe returns unit
    call ASE_Open(name, 'Hpal', spell)
    return ASE_Foe(foe, 290.0, 0.0, ASE_Friend(200.0))
endfunction

function ASE_Three takes string name, integer spell returns nothing
    call ASE_On(name, spell, 'hfoo')
    call ASE_Foe('hfoo', 70.0, 60.0, ase_h[ase_n - 1])
    call ASE_Foe('hfoo', 70.0, -60.0, ase_h[ase_n - 1])
endfunction

function ASE_Stands takes string name, integer spell, integer foe, real away returns nothing
    call ASE_Open(name, 'Hpal', spell)
    call PauseUnit(CreateUnit(Player(0), foe, ase_x + away, ase_y, 180.0), true)
endfunction

function ASE_Pair takes string name, integer spell returns nothing
    call ASE_On(name, spell, 'hfoo')
    call ASE_Foe('hfoo', 70.0, 60.0, ase_h[ase_n - 1])
endfunction

function ASE_One takes nothing returns boolean
    if ase_round == 1 then
        call ASE_Three("fork-three", 'ANfl')
        call ASE_Three("howl-three", 'ANht')
        call ASE_Three("fan-three", 'AEfk')
    elseif ase_round == 2 then
        call ASE_Hold(ASE_On("cyclone-footman-420", 'Acyc', 'hfoo'), 420.0)
        call ASE_Pair("howl-two", 'ANht')
        call ASE_Pair("fan-two", 'AEfk')
    elseif ase_round == 3 then
        call ASE_Hold(ASE_On("charm-footman-420", 'ANch', 'hfoo'), 420.0)
        call ASE_On("water-one", 'AHwe', 'hfoo')
        call ASE_Three("water-three", 'AHwe')
    elseif ase_round == 4 then
        call ASE_Stands("cyclone-stands-500", 'Acyc', 'hfoo', 500.0)
        call ASE_On("water-half", 'AHwe', 'hfoo')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
        call ASE_On("image-full", 'AOmi', 'hfoo')
    elseif ase_round == 5 then
        call ASE_Three("flame-three", 'AHfs')
        call ASE_On("avatar-full", 'AHav', 'hfoo')
        call ASE_On("avatar-half", 'AHav', 'hfoo')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
    elseif ase_round == 6 then
        call ASE_On("flame-one", 'AHfs', 'hfoo')
        call ASE_On("shield-full", 'AHds', 'hfoo')
        call ASE_On("shield-half", 'AHds', 'hfoo')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
    elseif ase_round == 7 then
        call ASE_Stands("blizzard-two", 'AHbz', 'hfoo', 500.0)
        call PauseUnit(CreateUnit(Player(0), 'hfoo', ase_x + 500.0, 80.0, 180.0), true)
        call ASE_On("walk-full", 'AOwk', 'hfoo')
        call ASE_On("walk-190", 'AOwk', 'hfoo')
        call ASE_Hold(ase_h[ase_n - 1], 190.0)
    elseif ase_round == 8 then
        call ASE_Stands("blizzard-one", 'AHbz', 'hfoo', 500.0)
        call ASE_On("immolation-one", 'AEim', 'hfoo')
        call ASE_Three("immolation-three", 'AEim')
    else
        return false
    endif
    return true
endfunction

function ASE_Two takes nothing returns boolean
    if ase_round == 9 then
        call ASE_Three("swarm-three", 'AUcs')
        call ASE_Three("starfall-three", 'AEsf')
        call ASE_Three("locust-three", 'AUls')
    elseif ase_round == 10 then
        call ASE_Three("impale-three", 'AUim')
        call ASE_Three("clap-three", 'AHtc')
        call ASE_Pair("clap-two-half", 'AHtc')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
    elseif ase_round == 11 then
        call ASE_Three("rockets-three", 'ANcs')
        call ASE_On("shift-full", 'AEme', 'hfoo')
        call ASE_On("shift-half", 'AEme', 'hfoo')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
    elseif ase_round == 12 then
        call ASE_On("devour-footman", 'Adev', 'hfoo')
        call ASE_On("wolves-one", 'AOsf', 'hfoo')
        call ASE_Pair("wolves-two", 'AOsf')
    elseif ase_round == 13 then
        call ASE_Three("breath-three", 'ANbf')
        call ASE_On("image-half", 'AOmi', 'hfoo')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
        call ASE_Three("whirl-three", 'AOww')
    elseif ase_round == 14 then
        call ASE_Hold(ASE_On("transmute-600", 'ANtm', 'hkni'), 700.0)
        call ASE_Three("stampede-three", 'ANst')
        call ASE_Three("roar-three", 'Aroa')
    elseif ase_round == 15 then
        call ASE_Stands("rain-two", 'ANrf', 'hfoo', 500.0)
        call PauseUnit(CreateUnit(Player(0), 'hfoo', ase_x + 500.0, 80.0, 180.0), true)
        call ASE_On("bear-half", 'ANsg', 'hfoo')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
        call ASE_Pair("stomp-two-half", 'AOws')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
    elseif ase_round == 16 then
        call ASE_Stands("rockets-stand-500", 'ANcs', 'hfoo', 500.0)
        call PauseUnit(CreateUnit(Player(0), 'hfoo', ase_x + 500.0, 80.0, 180.0), true)
        call ASE_Pair("rockets-two", 'ANcs')
        call ASE_Pair("swarm-two-half", 'AUcs')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
    elseif ase_round == 17 then
        call ASE_On("whirl-one", 'AOww', 'hfoo')
        call ASE_Three("whirl-three-half", 'AOww')
        call ASE_Hold(ase_h[ase_n - 1], 300.0)
    else
        return false
    endif
    return true
endfunction

function ASE_Tick takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ase_holds
        call SetUnitState(ase_held[i], UNIT_STATE_LIFE, ase_life[i])
        set i = i + 1
    endloop
endfunction

function ASE_Fell takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function ASE_Next takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i >= ase_n
        if ase_what[i] == "" then
            set ase_what[i] = " none"
        endif
        call Preload("PROBE cast " + ASE_Side() + ase_name[i] + ase_what[i])
        call Preload("PROBE time " + ASE_Side() + ase_name[i] + ase_when[i])
        set i = i + 1
    endloop
    set ase_n = 0
    set ase_holds = 0
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ASE_Clear)
    call DestroyGroup(g)
    call EnumDestructablesInRect(bj_mapInitialPlayableArea, null, function ASE_Fell)
    set ase_round = ase_round + 1
    call CreateUnit(Player(1), 'hcas', 3000.0, 3000.0, 270.0)
    call TimerStart(ase_clock, 1000.0, false, null)
    if not ASE_One() and not ASE_Two() then
        call ASE_End()
        return
    endif
    call TimerStart(CreateTimer(), 4.5, false, function ASE_Next)
endfunction

function ASE_Learn takes player p returns nothing
    call SetPlayerTechResearched(p, 'Rhst', 2)
    call SetPlayerTechResearched(p, 'Rune', 2)
    call SetPlayerTechResearched(p, 'Roen', 1)
    call SetPlayerTechResearched(p, 'Redt', 2)
endfunction

function ASE_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set ase_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function ASE_Cast)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call ASE_Learn(Player(1))
    call ASE_Learn(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TimerStart(CreateTimer(), 0.1, true, function ASE_Tick)
    call Preload("PROBE sides ally=" + ASE_B(GetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE)) + " computer=" + ASE_B(GetPlayerController(Player(1)) == MAP_CONTROL_COMPUTER))
    call ASE_Next()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ASE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ASE_Run)
endfunction
