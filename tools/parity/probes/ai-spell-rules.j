// Which enemy a computer's unit and a creep cast at, and when (#3255, #2345, #1247; docs/games/warcraft-3/ai-spell-rules.md).
// One room per rule on a flat map whose Player 1 is a computer without a script. In each room a Paladin has one spell and full
// mana, and somebody strikes it or a friend 200 away. All rounds run twice, for the computer and for Neutral Hostile. Row
// `cast SIDE ROOM` lists the spells that took effect in the room and at whom, row `time SIDE ROOM` when, in seconds since the
// round began. Both sides give one order at a target a second, so a round holds two or three rooms.
// Run: tools/oww.py parity ai-spell-rules --ensure --timeout 500 --stock MAP
// (a flat map of 64 tiles whose Player 1 is a computer)
//
// globals
//     timer asr_clock = null
//     unit array asr_h
//     string array asr_name
//     string array asr_what
//     string array asr_when
//     unit array asr_held
//     real array asr_life
//     integer asr_holds = 0
//     integer asr_n = 0
//     integer asr_round = 0
//     integer asr_side = 1
//     real asr_x = 0.0
//     real asr_y = 0.0
// endglobals

function ASR_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function ASR_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function ASR_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ai-spell-rules.txt")
endfunction

function ASR_Id takes integer id returns string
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

function ASR_Side takes nothing returns string
    if asr_side == 1 then
        return "computer "
    endif
    return "creep "
endfunction

function ASR_Cast takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local unit t = GetSpellTargetUnit()
    local string s = ASR_Id(GetSpellAbilityId())
    local integer i = 0
    if t != null then
        set s = s + "-" + ASR_Id(GetUnitTypeId(t))
    endif
    loop
        exitwhen i >= asr_n
        if u == asr_h[i] then
            set asr_what[i] = asr_what[i] + " " + s
            set asr_when[i] = asr_when[i] + " " + R2S(TimerGetElapsed(asr_clock))
        endif
        set i = i + 1
    endloop
endfunction

function ASR_Hold takes unit u, real life returns nothing
    set asr_held[asr_holds] = u
    set asr_life[asr_holds] = life
    set asr_holds = asr_holds + 1
    call SetUnitState(u, UNIT_STATE_LIFE, life)
endfunction

function ASR_Open takes string name, integer id, integer spell returns nothing
    set asr_name[asr_n] = name
    set asr_what[asr_n] = ""
    set asr_when[asr_n] = ""
    set asr_x = -1900.0 + 1900.0 * asr_n
    set asr_y = 0.0
    set asr_h[asr_n] = CreateUnit(Player(asr_side), id, asr_x, asr_y, 0.0)
    if spell != 0 then
        call UnitAddAbility(asr_h[asr_n], spell)
    endif
    call SetUnitState(asr_h[asr_n], UNIT_STATE_MANA, GetUnitState(asr_h[asr_n], UNIT_STATE_MAX_MANA))
    set asr_n = asr_n + 1
endfunction

function ASR_Foe takes integer id, real dx, real dy, unit victim returns unit
    local unit u = CreateUnit(Player(0), id, asr_x + dx, asr_y + dy, 180.0)
    call IssueTargetOrder(u, "attack", victim)
    return u
endfunction

function ASR_Friend takes real dx returns unit
    return CreateUnit(Player(asr_side), 'hfoo', asr_x + dx, asr_y, 0.0)
endfunction

function ASR_On takes string name, integer spell, integer foe returns unit
    call ASR_Open(name, 'Hpal', spell)
    return ASR_Foe(foe, 100.0, 0.0, asr_h[asr_n - 1])
endfunction

function ASR_Near takes string name, integer spell, integer foe returns unit
    call ASR_Open(name, 'Hpal', spell)
    return ASR_Foe(foe, 290.0, 0.0, ASR_Friend(200.0))
endfunction

function ASR_Three takes string name, integer spell returns nothing
    call ASR_On(name, spell, 'hfoo')
    call ASR_Foe('hfoo', 70.0, 60.0, asr_h[asr_n - 1])
    call ASR_Foe('hfoo', 70.0, -60.0, asr_h[asr_n - 1])
endfunction

function ASR_Stands takes string name, integer spell, integer foe, real away returns nothing
    call ASR_Open(name, 'Hpal', spell)
    call PauseUnit(CreateUnit(Player(0), foe, asr_x + away, asr_y, 180.0), true)
endfunction

function ASR_One takes nothing returns boolean
    if asr_round == 1 then
        call ASR_Near("bolt-hero-friend", 'AHtb', 'Obla')
        call ASR_On("bolt-footman", 'AHtb', 'hfoo')
        call ASR_On("hex-footman", 'AOhx', 'hfoo')
    elseif asr_round == 2 then
        call ASR_Hold(ASR_On("bolt-footman-200", 'AHtb', 'hfoo'), 200.0)
        call ASR_Hold(ASR_Near("bolt-friend-200", 'AHtb', 'hfoo'), 200.0)
        call ASR_On("hex-hero", 'AOhx', 'Obla')
    elseif asr_round == 3 then
        call ASR_On("hex-knight", 'AOhx', 'hkni')
        call ASR_On("bolt-caster-390", 'AHtb', 'hfoo')
        call ASR_Hold(asr_h[asr_n - 1], 390.0)
        call ASR_On("cripple-footman", 'Acri', 'hfoo')
    elseif asr_round == 4 then
        call ASR_On("banish-knight", 'AHbn', 'hkni')
        call ASR_On("cripple-knight", 'Acri', 'hkni')
        call ASR_On("cripple-hero", 'Acri', 'Obla')
    elseif asr_round == 5 then
        call ASR_On("poly-footman", 'Aply', 'hfoo')
        call ASR_On("poly-knight", 'Aply', 'hkni')
        call SetUnitState(ASR_On("poly-sorceress", 'Aply', 'hsor'), UNIT_STATE_MANA, 200.0)
    elseif asr_round == 6 then
        call ASR_On("roots-footman", 'AEer', 'hfoo')
        call ASR_Hold(ASR_On("roots-footman-100", 'AEer', 'hfoo'), 100.0)
        call ASR_On("roots-hero", 'AEer', 'Obla')
    elseif asr_round == 7 then
        call ASR_On("net-footman", 'Aens', 'hfoo')
        call ASR_On("net-knight", 'Aens', 'hkni')
        call ASR_On("net-hero", 'Aens', 'Obla')
    elseif asr_round == 8 then
        call ASR_Hold(ASR_On("net-hero-250", 'Aens', 'Obla'), 250.0)
        call ASR_On("cyclone-footman", 'Acyc', 'hfoo')
        call ASR_Hold(ASR_On("cyclone-footman-390", 'Acyc', 'hfoo'), 390.0)
    elseif asr_round == 9 then
        call ASR_On("purge-footman", 'Aprg', 'hfoo')
        call ASR_On("purge-rifleman", 'Aprg', 'hrif')
        call ASR_On("doom-footman", 'ANdo', 'hfoo')
    else
        return false
    endif
    return true
endfunction

function ASR_Two takes nothing returns boolean
    local unit u
    if asr_round == 10 then
        call ASR_On("doom-caster-390", 'ANdo', 'hfoo')
        call ASR_Hold(asr_h[asr_n - 1], 390.0)
        call SetUnitState(ASR_On("siphon-sorceress", 'AHdr', 'hsor'), UNIT_STATE_MANA, 200.0)
        call SetUnitState(asr_h[asr_n - 1], UNIT_STATE_MANA, 20.0)
        call ASR_On("siphon-footman", 'AHdr', 'hfoo')
        call SetUnitState(asr_h[asr_n - 1], UNIT_STATE_MANA, 20.0)
    elseif asr_round == 11 then
        call ASR_On("burn-hero", 'AEmb', 'Obla')
        call ASR_On("burn-footman", 'AEmb', 'hfoo')
        call ASR_On("chain-one", 'AOcl', 'hfoo')
    elseif asr_round == 12 then
        call ASR_Three("chain-three", 'AOcl')
        call ASR_On("chain-hero", 'AOcl', 'Obla')
        call ASR_On("nova-one", 'AUfn', 'hfoo')
    elseif asr_round == 13 then
        call ASR_On("nova-hero", 'AUfn', 'Obla')
        call ASR_On("wave-one", 'AOsh', 'hfoo')
        call ASR_Three("wave-three", 'AOsh')
    elseif asr_round == 14 then
        call ASR_On("stomp-two", 'AOws', 'hfoo')
        call ASR_Foe('hfoo', 70.0, 90.0, asr_h[asr_n - 1])
        call ASR_Three("stomp-three", 'AOws')
        call ASR_On("sleep-one", 'AUsl', 'hfoo')
    elseif asr_round == 15 then
        call ASR_Three("sleep-three", 'AUsl')
        call ASR_On("shadow-footman", 'AEsh', 'hfoo')
        call ASR_On("shadow-knight", 'AEsh', 'hkni')
    elseif asr_round == 16 then
        call ASR_On("shadow-hero", 'AEsh', 'Obla')
        call ASR_On("soul-hero", 'ANso', 'Obla')
        call ASR_On("soul-footman", 'ANso', 'hfoo')
    elseif asr_round == 17 then
        call ASR_On("acid-hero", 'ANab', 'Obla')
        call ASR_On("acid-footman", 'ANab', 'hfoo')
        call ASR_On("light-friend-full", 'AHhb', 'hfoo')
    else
        return false
    endif
    return true
endfunction

function ASR_More takes nothing returns boolean
    local unit u
    if asr_round == 18 then
        call ASR_Open("light-friend-90", 'Hpal', 'AHhb')
        set u = ASR_Friend(200.0)
        call ASR_Hold(u, 90.0)
        call ASR_Foe('hfoo', 290.0, 0.0, u)
        call ASR_Open("taunt-own", 'Hpal', 'Atau')
        call ASR_Foe('hfoo', 100.0, 0.0, asr_h[asr_n - 1])
        call ASR_Near("taunt-friend", 'Atau', 'hfoo')
    elseif asr_round == 19 then
        call CreateDestructable('LTlt', 1900.0 - 1900.0 * 2 - 256.0, 256.0, 270.0, 1.0, 0)
        call ASR_On("club-own", 'Agra', 'hfoo')
        call CreateDestructable('LTlt', -256.0, 256.0, 270.0, 1.0, 0)
        call ASR_Near("club-friend", 'Agra', 'hfoo')
        call SetPlayerTechResearched(Player(asr_side), 'Rhde', 1)
        call ASR_Open("defend", 'hfoo', 0)
        call ASR_Foe('hrif', 350.0, 0.0, asr_h[asr_n - 1])
    elseif asr_round == 20 then
        call ASR_Stands("hex-stands-500", 'AOhx', 'hkni', 500.0)
        call ASR_Stands("net-stands-600", 'Aens', 'hkni', 600.0)
        call ASR_Stands("bolt-stands-500", 'AHtb', 'Obla', 500.0)
    elseif asr_round == 21 then
        call ASR_On("haze-footman", 'ANdh', 'hfoo')
        call SetUnitState(ASR_On("haze-sorceress", 'ANdh', 'hsor'), UNIT_STATE_MANA, 200.0)
        call ASR_On("charm-footman", 'ANch', 'hfoo')
    elseif asr_round == 22 then
        call ASR_On("charm-peasant", 'ANch', 'hpea')
        call ASR_On("fork-one", 'ANfl', 'hfoo')
        call ASR_Three("fork-three", 'ANfl')
    elseif asr_round == 23 then
        call ASR_On("purge-summoned", 'Aprg', 'hwat')
        call ASR_On("banish-footman", 'AHbn', 'hfoo')
        call ASR_Three("nova-three", 'AUfn')
    elseif asr_round == 24 then
        call ASR_On("net-second-600", 'Aens', 'hfoo')
        call PauseUnit(CreateUnit(Player(0), 'hkni', asr_x + 600.0, asr_y, 180.0), true)
        call ASR_Stands("poly-stands-500", 'Aply', 'hkni', 500.0)
        call ASR_Stands("cyclone-stands-500", 'Acyc', 'hfoo', 500.0)
    else
        return false
    endif
    return true
endfunction

function ASR_Tick takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= asr_holds
        call SetUnitState(asr_held[i], UNIT_STATE_LIFE, asr_life[i])
        set i = i + 1
    endloop
endfunction

function ASR_Fell takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function ASR_Next takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i >= asr_n
        if asr_what[i] == "" then
            set asr_what[i] = " none"
        endif
        call Preload("PROBE cast " + ASR_Side() + asr_name[i] + asr_what[i])
        call Preload("PROBE time " + ASR_Side() + asr_name[i] + asr_when[i])
        set i = i + 1
    endloop
    set asr_n = 0
    set asr_holds = 0
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ASR_Clear)
    call DestroyGroup(g)
    call EnumDestructablesInRect(bj_mapInitialPlayableArea, null, function ASR_Fell)
    set asr_round = asr_round + 1
    call CreateUnit(Player(1), 'hcas', 3000.0, 3000.0, 270.0)
    call TimerStart(asr_clock, 1000.0, false, null)
    if not ASR_One() and not ASR_Two() and not ASR_More() then
        if asr_side != 1 then
            call ASR_End()
            return
        endif
        set asr_side = PLAYER_NEUTRAL_AGGRESSIVE
        set asr_round = 1
        call ASR_One()
    endif
    call TimerStart(CreateTimer(), 4.5, false, function ASR_Next)
endfunction

function ASR_Learn takes player p returns nothing
    call SetPlayerTechResearched(p, 'Rhst', 2)
    call SetPlayerTechResearched(p, 'Rune', 2)
    call SetPlayerTechResearched(p, 'Roen', 1)
    call SetPlayerTechResearched(p, 'Redt', 2)
endfunction

function ASR_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set asr_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function ASR_Cast)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call ASR_Learn(Player(1))
    call ASR_Learn(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TimerStart(CreateTimer(), 0.1, true, function ASR_Tick)
    call Preload("PROBE sides ally=" + ASR_B(GetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE)) + " computer=" + ASR_B(GetPlayerController(Player(1)) == MAP_CONTROL_COMPUTER))
    call ASR_Next()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function ASR_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function ASR_Run)
endfunction
