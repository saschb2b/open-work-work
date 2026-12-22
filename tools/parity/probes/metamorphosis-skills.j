//===========================================================================
// PROBE: a Hero's skills in and after its other form (#3321). Each Hero of player 0 learns what its row names, takes its
// form at 1 s and is read before it, in it and after it. A row "NAME t=T WHEN type LEVELS points=P" names the level of
// each skill of the Hero's list, in the list's order, and the skill points left.
//   none   Demon Hunter, level 6, Metamorphosis alone; some  level 10, Mana Burn 3, Evasion 2 and Metamorphosis
//   learn  Demon Hunter, level 10, Metamorphosis alone, learns Immolation while it is a demon
//   evil   Illidan (Eevi), level 6, his Metamorphosis alone; born  a demon form (Edmm) made by CreateUnit, level 6
//   rage   Alchemist, Healing Spray 2 and Chemical Rage; robo  Tinker, Pocket Factory 2 and Robo-Goblin, back at 20 s
// In the form (5 s) every Demon Hunter is ordered `immolation`: "order NAME true|false", and the buff at 7 s.
// `python3 tools/oww.py parity tools/parity/probes/metamorphosis-skills.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ms_u
//     string array ms_name
//     string array ms_on
//     integer array ms_skill
//     integer ms_n = 0
//     integer ms_tick = 0
// endglobals
//===========================================================================
function MS_Log takes integer i, string when returns nothing
    local unit u = ms_u[i]
    local integer k = 0
    local string s = "PROBE " + ms_name[i] + " t=" + I2S(ms_tick) + " " + when + " " + GetObjectName(GetUnitTypeId(u))
    loop
        exitwhen k >= 4
        set s = s + " " + I2S(GetUnitAbilityLevel(u, ms_skill[i * 4 + k]))
        set k = k + 1
    endloop
    call Preload(s + " points=" + I2S(GetHeroSkillPoints(u)))
    set u = null
endfunction

function MS_Add takes string name, integer ut, integer level, string on, integer a, integer b, integer c, integer d returns integer
    local integer i = ms_n
    set ms_u[i] = CreateUnit(Player(0), ut, -2750.0 + I2R(ModuloInteger(i, 3)) * 1500.0, -1500.0 + I2R(i / 3) * 1500.0, 0.0)
    call SetHeroLevel(ms_u[i], level, false)
    call SetUnitAcquireRange(ms_u[i], 0.0)
    set ms_name[i] = name
    set ms_on[i] = on
    set ms_skill[i * 4] = a
    set ms_skill[i * 4 + 1] = b
    set ms_skill[i * 4 + 2] = c
    set ms_skill[i * 4 + 3] = d
    set ms_n = ms_n + 1
    return i
endfunction

function MS_Learn takes integer i, integer skill, integer times returns nothing
    loop
        exitwhen times <= 0
        call SelectHeroSkill(ms_u[i], skill)
        set times = times - 1
    endloop
endfunction

function MS_All takes string when returns nothing
    local integer i = 0
    loop
        exitwhen i >= ms_n
        call MS_Log(i, when)
        set i = i + 1
    endloop
endfunction

function MS_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MS_Tick takes nothing returns nothing
    local integer i = 0
    set ms_tick = ms_tick + 1
    if ms_tick == 9 then
        call MS_All("before")
    elseif ms_tick == 10 then
        loop
            exitwhen i >= ms_n
            call SetUnitState(ms_u[i], UNIT_STATE_MANA, 1000.0)
            if ms_on[i] != "" then
                call Preload("PROBE on " + ms_name[i] + " " + MS_Bool(IssueImmediateOrder(ms_u[i], ms_on[i])))
            endif
            set i = i + 1
        endloop
    elseif ms_tick == 40 then
        call MS_All("form")
        call MS_Learn(2, 'AEim', 1)
    elseif ms_tick == 45 then
        call MS_All("learned")
    elseif ms_tick == 50 then
        loop
            exitwhen i >= 5
            call Preload("PROBE order " + ms_name[i] + " " + MS_Bool(IssueImmediateOrder(ms_u[i], "immolation")))
            set i = i + 1
        endloop
    elseif ms_tick == 70 then
        loop
            exitwhen i >= 5
            call Preload("PROBE burns " + ms_name[i] + " " + I2S(GetUnitAbilityLevel(ms_u[i], 'BEim')))
            set i = i + 1
        endloop
    elseif ms_tick == 200 then
        call IssueImmediateOrder(ms_u[6], "unrobogoblin")
    elseif ms_tick == 700 then
        call MS_All("after")
        call Preload("PROBE done S end")
        call PreloadGenEnd("metamorphosis-skills.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    set i = MS_Add("none", 'Edem', 6, "metamorphosis", 'AEmb', 'AEim', 'AEev', 'AEme')
    call MS_Learn(i, 'AEme', 1)
    set i = MS_Add("some", 'Edem', 10, "metamorphosis", 'AEmb', 'AEim', 'AEev', 'AEme')
    call MS_Learn(i, 'AEmb', 3)
    call MS_Learn(i, 'AEev', 2)
    call MS_Learn(i, 'AEme', 1)
    set i = MS_Add("learn", 'Edem', 10, "metamorphosis", 'AEmb', 'AEim', 'AEev', 'AEme')
    call MS_Learn(i, 'AEme', 1)
    set i = MS_Add("evil", 'Eevi', 6, "metamorphosis", 'AEmb', 'AEim', 'AEev', 'AEvi')
    call MS_Learn(i, 'AEvi', 1)
    set i = MS_Add("born", 'Edmm', 6, "", 'AEmb', 'AEim', 'AEev', 'AEme')
    set i = MS_Add("rage", 'Nalc', 10, "chemicalrage", 'ANhs', 'ANab', 'ANtm', 'ANcr')
    call MS_Learn(i, 'ANhs', 2)
    call MS_Learn(i, 'ANcr', 1)
    set i = MS_Add("robo", 'Ntin', 10, "robogoblin", 'ANsy', 'ANcs', 'ANeg', 'ANrg')
    call MS_Learn(i, 'ANsy', 2)
    call MS_Learn(i, 'ANrg', 1)
    call TimerStart(CreateTimer(), 0.1, true, function MS_Tick)
endfunction
