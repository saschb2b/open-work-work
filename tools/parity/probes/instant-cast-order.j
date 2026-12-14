//===========================================================================
// PROBE (issue #2184): does a script's no-target cast fire its issued-order event before its spell events? Robo-Goblin
// did (hero-morphs.j); this asks the same of Avatar, Wind Walk, Divine Shield (instant) and War Stomp (cast point).
// Each level 10 Hero of player 0, the ability learned, 1000 mana, is ordered by IssueImmediateOrder at 1 s. Each order
// and spell event is logged with a running number, and a line after the native returns, so the log shows what ran
// inside the call and in which order. To 6 s.
// `python3 tools/oww.py parity tools/parity/probes/instant-cast-order.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ic_u
//     string array ic_name
//     string array ic_order
//     integer ic_n = 0
//     integer ic_seq = 0
//     integer ic_tick = 0
// endglobals
//===========================================================================
function IC_Log takes integer i, string s returns nothing
    set ic_seq = ic_seq + 1
    call Preload("PROBE " + ic_name[i] + " #" + I2S(ic_seq) + " t=" + I2S(ic_tick) + " " + s)
endfunction

function IC_Find takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= ic_n
        if ic_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function IC_Add takes string name, integer ut, integer abil, string ord returns nothing
    local unit h = CreateUnit(Player(0), ut, -2400.0 + I2R(ic_n) * 600.0, -400.0, 270.0)
    call SetHeroLevel(h, 10, false)
    call SelectHeroSkill(h, abil)
    call SetUnitState(h, UNIT_STATE_MANA, 1000.0)
    call SetUnitAcquireRange(h, 0.0)
    set ic_u[ic_n] = h
    set ic_name[ic_n] = name
    set ic_order[ic_n] = ord
    set ic_n = ic_n + 1
    set h = null
endfunction

function IC_OrderEvent takes nothing returns nothing
    local integer i = IC_Find(GetTriggerUnit())
    if i >= 0 then
        call IC_Log(i, "order " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function IC_SpellEvent takes nothing returns nothing
    local integer i = IC_Find(GetTriggerUnit())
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
        call IC_Log(i, k + " " + GetObjectName(GetSpellAbilityId()))
    endif
    set e = null
endfunction

function IC_Tick takes nothing returns nothing
    local integer i = 0
    local boolean ok
    set ic_tick = ic_tick + 1
    if ic_tick == 10 then
        loop
            exitwhen i >= ic_n
            set ok = IssueImmediateOrder(ic_u[i], ic_order[i])
            call IC_Log(i, "returned ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)))
            set i = i + 1
        endloop
    endif
    if ic_tick >= 60 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("instant-cast-order.txt")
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
    call IC_Add("avatar", 'Hmkg', 'AHav', "avatar")
    call IC_Add("windwalk", 'Obla', 'AOwk', "windwalk")
    call IC_Add("divineshield", 'Hpal', 'AHds', "divineshield")
    call IC_Add("warstomp", 'Otch', 'AOws', "stomp")
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function IC_OrderEvent)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(e, function IC_SpellEvent)
    call TimerStart(CreateTimer(), 0.1, true, function IC_Tick)
endfunction
