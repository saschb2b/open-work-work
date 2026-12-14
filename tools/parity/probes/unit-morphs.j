//===========================================================================
// PROBE: unit morphs and toggles. Each scene is one unit of player 0 at half life and half mana (all upgrades it
// needs researched) that gets an order at 1 s and the reverse order at 15 s: Bear Form, Storm Crow Form, Burrow,
// Stone Form, Ethereal Form, Destroyer Form, Berserk, Defend. Logged in ticks of 0.1 s: each order event, each change
// of unit type with the unit's life, max life, mana, max mana, armor, attack cooldown, its buff level and its current
// order at that moment, and a snapshot of the same every 5 s.
// `python3 tools/oww.py parity tools/parity/probes/unit-morphs.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array um_u
//     string array um_name
//     string array um_on
//     string array um_off
//     integer array um_buff
//     integer array um_type
//     integer um_n = 0
//     integer um_tick = 0
// endglobals
//===========================================================================
function UM_State takes integer i returns string
    local unit u = um_u[i]
    local string s = GetObjectName(GetUnitTypeId(u)) + " life=" + I2S(R2I(GetWidgetLife(u))) + "/" + I2S(BlzGetUnitMaxHP(u))
    set s = s + " mana=" + I2S(R2I(GetUnitState(u, UNIT_STATE_MANA))) + "/" + I2S(BlzGetUnitMaxMana(u))
    set s = s + " armor10=" + I2S(R2I(BlzGetUnitArmor(u) * 10.0)) + " cool100=" + I2S(R2I(BlzGetUnitAttackCooldown(u, 0) * 100.0 + 0.5))
    set s = s + " buff=" + I2S(GetUnitAbilityLevel(u, um_buff[i])) + " ord=" + OrderId2String(GetUnitCurrentOrder(u))
    set u = null
    return s
endfunction

function UM_Log takes integer i, string s returns nothing
    call Preload("PROBE " + um_name[i] + " t=" + I2S(um_tick) + " " + s)
endfunction

function UM_Add takes string name, integer ut, string on, string off, integer buff returns nothing
    local integer i = um_n
    local real x = -2750.0 + I2R(ModuloInteger(i, 4)) * 1500.0
    local real y = -1500.0 + I2R(i / 4) * 1500.0
    set um_u[i] = CreateUnit(Player(0), ut, x, y, 0.0)
    call SetUnitAcquireRange(um_u[i], 0.0)
    call SetWidgetLife(um_u[i], GetUnitState(um_u[i], UNIT_STATE_MAX_LIFE) * 0.5)
    call SetUnitState(um_u[i], UNIT_STATE_MANA, GetUnitState(um_u[i], UNIT_STATE_MAX_MANA) * 0.5)
    set um_name[i] = name
    set um_on[i] = on
    set um_off[i] = off
    set um_buff[i] = buff
    set um_type[i] = ut
    set um_n = um_n + 1
endfunction

function UM_Find takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= um_n
        if um_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function UM_OrderEvent takes nothing returns nothing
    local integer i = UM_Find(GetTriggerUnit())
    if i >= 0 then
        call UM_Log(i, "order " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function UM_Cast takes nothing returns nothing
    local integer i = UM_Find(GetTriggerUnit())
    if i >= 0 then
        call UM_Log(i, "effect " + GetObjectName(GetSpellAbilityId()))
    endif
endfunction

function UM_Tick takes nothing returns nothing
    local integer i = 0
    local integer ty
    set um_tick = um_tick + 1
    loop
        exitwhen i >= um_n
        set ty = GetUnitTypeId(um_u[i])
        if ty != um_type[i] then
            set um_type[i] = ty
            call UM_Log(i, "type " + UM_State(i))
        elseif ModuloInteger(um_tick, 50) == 0 then
            call UM_Log(i, "snap " + UM_State(i))
        endif
        if um_tick == 10 then
            if not IssueImmediateOrder(um_u[i], um_on[i]) then
                call UM_Log(i, "refused " + um_on[i])
            endif
        elseif um_tick == 150 then
            if not IssueImmediateOrder(um_u[i], um_off[i]) then
                call UM_Log(i, "refused " + um_off[i])
            endif
        endif
        set i = i + 1
    endloop
    if um_tick >= 300 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-morphs.txt")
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
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Rusp', 1)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerTechResearched(Player(0), 'Robk', 1)
    call UM_Add("bear", 'edoc', "bearform", "unbearform", 0)
    call UM_Add("crow", 'edot', "ravenform", "unravenform", 0)
    call UM_Add("burrow", 'ucry', "burrow", "unburrow", 0)
    call UM_Add("stone", 'ugar', "stoneform", "unstoneform", 0)
    call UM_Add("ethereal", 'ospw', "etherealform", "corporealform", 'Beth')
    call UM_Add("destroyer", 'uobs', "sphinxform", "unsphinxform", 0)
    call UM_Add("berserk", 'otbk', "berserk", "stop", 'Bbsk')
    call UM_Add("defend", 'hfoo', "defend", "undefend", 'Bdef')
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function UM_OrderEvent)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(e, function UM_Cast)
    call TimerStart(CreateTimer(), 0.1, true, function UM_Tick)
endfunction
