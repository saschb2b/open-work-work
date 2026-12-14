//===========================================================================
// PROBE: Hero morphs (issue #1830). Metamorphosis (Demon Hunter), Chemical Rage (Alchemist) and Robo-Goblin (Tinker),
// each on a level 10 Hero of player 0 with the ability at level 1 and 1000 mana, twice: plain, and "trig" with
// BlzSetUnitArmor(h, 0) and UnitRemoveAbility(h, 'Aatk') before the order. Ordered at 1 s; Robo-Goblin is ordered back
// at 20 s. Logged in ticks of 0.1 s: each spell event (channel, cast, effect, finish, endcast) and order event, each
// change of unit type, armor, Aatk level, max life or buff, and a snapshot every 5 s, to 70 s.
// `python3 tools/oww.py parity tools/parity/probes/hero-morphs.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array hm_u
//     string array hm_name
//     string array hm_on
//     string array hm_off
//     string array hm_last
//     integer array hm_buff
//     integer hm_n = 0
//     integer hm_tick = 0
// endglobals
//===========================================================================
function HM_State takes integer i returns string
    local unit u = hm_u[i]
    local string s = GetObjectName(GetUnitTypeId(u)) + " armor10=" + I2S(R2I(BlzGetUnitArmor(u) * 10.0 + 0.5))
    set s = s + " atk=" + I2S(GetUnitAbilityLevel(u, 'Aatk')) + " maxhp=" + I2S(BlzGetUnitMaxHP(u))
    set s = s + " buff=" + I2S(GetUnitAbilityLevel(u, hm_buff[i])) + " ord=" + OrderId2String(GetUnitCurrentOrder(u))
    set u = null
    return s
endfunction

function HM_Log takes integer i, string s returns nothing
    call Preload("PROBE " + hm_name[i] + " t=" + I2S(hm_tick) + " " + s)
endfunction

function HM_Add takes string name, integer ut, integer abil, string on, string off, integer buff, boolean trig returns nothing
    local integer i = hm_n
    set hm_u[i] = CreateUnit(Player(0), ut, -2750.0 + I2R(ModuloInteger(i, 3)) * 1500.0, -1500.0 + I2R(i / 3) * 1500.0, 0.0)
    call SetHeroLevel(hm_u[i], 10, false)
    call SelectHeroSkill(hm_u[i], abil)
    call SetUnitAcquireRange(hm_u[i], 0.0)
    call SetUnitState(hm_u[i], UNIT_STATE_MANA, 1000.0)
    if trig then
        call BlzSetUnitArmor(hm_u[i], 0.0)
        call UnitRemoveAbility(hm_u[i], 'Aatk')
    endif
    set hm_name[i] = name
    set hm_on[i] = on
    set hm_off[i] = off
    set hm_buff[i] = buff
    set hm_last[i] = HM_State(i)
    set hm_n = hm_n + 1
endfunction

function HM_Find takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= hm_n
        if hm_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function HM_OrderEvent takes nothing returns nothing
    local integer i = HM_Find(GetTriggerUnit())
    if i >= 0 then
        call HM_Log(i, "order " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function HM_SpellEvent takes nothing returns nothing
    local integer i = HM_Find(GetTriggerUnit())
    local eventid e = GetTriggerEventId()
    local string k = "endcast"
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set k = "channel"
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set k = "cast"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set k = "effect"
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set k = "finish"
    endif
    if i >= 0 then
        call HM_Log(i, k + " " + GetObjectName(GetSpellAbilityId()) + " mana=" + I2S(R2I(GetUnitState(hm_u[i], UNIT_STATE_MANA))))
    endif
    set e = null
endfunction

function HM_Tick takes nothing returns nothing
    local integer i = 0
    local string s
    set hm_tick = hm_tick + 1
    loop
        exitwhen i >= hm_n
        set s = HM_State(i)
        if s != hm_last[i] then
            set hm_last[i] = s
            call HM_Log(i, "state " + s)
        elseif ModuloInteger(hm_tick, 50) == 0 then
            call HM_Log(i, "snap " + s)
        endif
        if hm_tick == 10 then
            if not IssueImmediateOrder(hm_u[i], hm_on[i]) then
                call HM_Log(i, "refused " + hm_on[i])
            endif
        elseif hm_tick == 200 and hm_off[i] != "" then
            if not IssueImmediateOrder(hm_u[i], hm_off[i]) then
                call HM_Log(i, "refused " + hm_off[i])
            endif
        endif
        set i = i + 1
    endloop
    if hm_tick >= 700 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("hero-morphs.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger e = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call HM_Add("meta", 'Edem', 'AEme', "metamorphosis", "", 'BEme', false)
    call HM_Add("meta-trig", 'Edem', 'AEme', "metamorphosis", "", 'BEme', true)
    call HM_Add("rage", 'Nalc', 'ANcr', "chemicalrage", "", 'BNcr', false)
    call HM_Add("rage-trig", 'Nalc', 'ANcr', "chemicalrage", "", 'BNcr', true)
    call HM_Add("robo", 'Ntin', 'ANrg', "robogoblin", "unrobogoblin", 0, false)
    call HM_Add("robo-trig", 'Ntin', 'ANrg', "robogoblin", "unrobogoblin", 0, true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function HM_OrderEvent)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(e, function HM_SpellEvent)
    call TimerStart(CreateTimer(), 0.1, true, function HM_Tick)
endfunction
