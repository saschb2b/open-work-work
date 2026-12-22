// PROBE (#3344): one order without a target to a unit with two spells on it. War Stomp casts both (shared-orders.j), Wind
// Walk and Divine Shield one (own-buff-recast.j). Here twelve kinds of pairs, each on a Sorceress of Player 0 that has 1000
// mana, 'a' added before 'b'. The order comes at 1, 4 and 7 s; the mana is filled before each.
// Rows: the pair, which order, its answer, the mana it cost, then the events after it with the seconds since the order: H
// channel, C cast, E effect, F finish, N endcast, each with the ability, a or b; "o" is the issued order.
// Run: tools/oww.py parity same-order-pairs --ensure --timeout 200
//
// globals
//     timer sop_clock = null
//     unit array sop_u
//     string array sop_name
//     string array sop_order
//     string array sop_log
//     string array sop_last
//     boolean array sop_said
//     integer array sop_a
//     integer array sop_b
//     integer sop_n = 0
//     integer sop_round = 0
//     real sop_at = 0.0
// endglobals

function SOP_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SOP_Log takes integer i, string what returns nothing
    local string at = R2SW(TimerGetElapsed(sop_clock) - sop_at, 1, 1)
    if at != sop_last[i] then
        set sop_log[i] = sop_log[i] + " " + at + ":"
        set sop_last[i] = at
    endif
    set sop_log[i] = sop_log[i] + " " + what
endfunction

function SOP_Spell takes string what returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i == 0 then
        return
    endif
    if GetSpellAbilityId() == sop_a[i] then
        call SOP_Log(i, what + "a")
    elseif GetSpellAbilityId() == sop_b[i] then
        call SOP_Log(i, what + "b")
    else
        call SOP_Log(i, what + "?")
    endif
endfunction

function SOP_H takes nothing returns nothing
    call SOP_Spell("H")
endfunction
function SOP_C takes nothing returns nothing
    call SOP_Spell("C")
endfunction
function SOP_E takes nothing returns nothing
    call SOP_Spell("E")
endfunction
function SOP_F takes nothing returns nothing
    call SOP_Spell("F")
endfunction
function SOP_N takes nothing returns nothing
    call SOP_Spell("N")
endfunction
function SOP_O takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 then
        call SOP_Log(i, "o")
    endif
endfunction

function SOP_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), what, null)
    call TriggerAddAction(t, run)
endfunction

function SOP_Pair takes string name, string order, integer a, integer b returns nothing
    local unit u
    set sop_n = sop_n + 1
    set u = CreateUnit(Player(0), 'hsor', GetStartLocationX(0) - 900.0 + 300.0 * ModuloInteger(sop_n, 5), GetStartLocationY(0) - 900.0 + 300.0 * (sop_n / 5), 270.0)
    call SetUnitUserData(u, sop_n)
    call UnitAddAbility(u, a)
    call UnitAddAbility(u, b)
    call BlzSetUnitMaxMana(u, 1000)
    set sop_u[sop_n] = u
    set sop_name[sop_n] = name
    set sop_order[sop_n] = order
    set sop_a[sop_n] = a
    set sop_b[sop_n] = b
endfunction

function SOP_Rows takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > sop_n
        set s = "PROBE " + sop_name[i] + " " + I2S(sop_round)
        if sop_said[i] then
            set s = s + " true"
        else
            set s = s + " false"
        endif
        call Preload(s + " mana " + I2S(R2I(1000.0 - GetUnitState(sop_u[i], UNIT_STATE_MANA) + 0.5)) + sop_log[i])
        set i = i + 1
    endloop
endfunction

function SOP_Orders takes nothing returns nothing
    local integer i = 1
    set sop_at = TimerGetElapsed(sop_clock)
    set sop_round = sop_round + 1
    loop
        exitwhen i > sop_n
        set sop_log[i] = ""
        set sop_last[i] = ""
        call SetUnitState(sop_u[i], UNIT_STATE_MANA, 1000.0)
        set sop_said[i] = IssueImmediateOrder(sop_u[i], sop_order[i])
        set i = i + 1
    endloop
endfunction

function SOP_Tick takes nothing returns nothing
    if sop_round > 0 then
        call SOP_Rows()
    endif
    if sop_round == 3 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("same-order-pairs.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call SOP_Orders()
endfunction

function SOP_Start takes nothing returns nothing
    call TimerStart(GetExpiredTimer(), 3.0, true, function SOP_Tick)
    call SOP_Tick()
endfunction

function SOP_Run takes nothing returns nothing
    set sop_clock = CreateTimer()
    call SOP_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function SOP_H)
    call SOP_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function SOP_C)
    call SOP_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function SOP_E)
    call SOP_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function SOP_F)
    call SOP_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function SOP_N)
    call SOP_Hear(EVENT_PLAYER_UNIT_ISSUED_ORDER, function SOP_O)
    call SOP_Pair("walk", "windwalk", 'AOwk', 'ANwk')
    call SOP_Pair("walk-turned", "windwalk", 'ANwk', 'AOwk')
    call SOP_Pair("shield", "divineshield", 'AHds', 'ACds')
    call SOP_Pair("shield-turned", "divineshield", 'ACds', 'AHds')
    call SOP_Pair("avatar", "avatar", 'AHav', 'ANav')
    call SOP_Pair("avatar-turned", "avatar", 'ANav', 'AHav')
    call SOP_Pair("roar", "roar", 'Aroa', 'ACro')
    call SOP_Pair("howl", "howlofterror", 'ANht', 'Acht')
    call SOP_Pair("clap", "creepthunderclap", 'ACtc', 'ACt2')
    call SOP_Pair("water", "waterelemental", 'AHwe', 'ACwe')
    call SOP_Pair("wolves", "spiritwolf", 'AOsf', 'ACsf')
    call SOP_Pair("taunt", "taunt", 'Atau', 'ANta')
    call SOP_Pair("minion", "wateryminion", 'ANwm', 'Aslp')
    call SOP_Pair("starfall", "starfall", 'AEsf', 'AEsb')
    call SOP_Pair("fire", "immolation", 'AEim', 'ACim')
    call SOP_Pair("three", "divineshield", 'AHds', 'ACds')
    call UnitAddAbility(sop_u[sop_n], 'AIdv')
    call TimerStart(sop_clock, 100.0, false, null)
    call TimerStart(CreateTimer(), 0.5, false, function SOP_Start)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SOP_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SOP_Run)
endfunction
