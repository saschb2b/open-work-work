//===========================================================================
// PROBE: invisibility, detection and cargo at night (time of day 0). Player 1 sees the whole map through a fog
// modifier. Scenes, all of player 0's units unless named: a Footman under Invisibility; an Archer standing (Shadowmeld)
// that walks off at 6 s; a Crypt Fiend that burrows at 1 s; burrowed Crypt Fiends at 600, 850, 1000 and 1300 from a
// Sentry Ward of player 1 placed at 1 s (true sight); a Shade; a Kodo Beast that devours a Neutral Passive Footman of
// 60 life; a Goblin Zeppelin that loads a Footman at 1 s and unloads all at 8 s. Logged in ticks of 0.1 s: every change
// of IsUnitInvisible and IsUnitVisible for player 1, of loaded and hidden states, the devoured unit's life each
// second, the Kodo's Devour buff, and order events of the Zeppelin and Kodo.
// `python3 tools/oww.py parity tools/parity/probes/unit-stealth-cargo.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array uc_u
//     string array uc_name
//     integer array uc_last
//     integer uc_n = 0
//     integer uc_tick = 0
//     unit uc_archer = null
//     unit uc_fiend = null
//     unit uc_wd = null
//     unit uc_kodo = null
//     unit uc_meal = null
//     unit uc_zep = null
//     unit uc_cargo = null
//     unit uc_sorc = null
// endglobals
//===========================================================================
function UC_Watch takes string name, unit u returns nothing
    set uc_u[uc_n] = u
    set uc_name[uc_n] = name
    set uc_last[uc_n] = -1
    set uc_n = uc_n + 1
endfunction

function UC_State takes unit u returns integer
    local integer s = 0
    if IsUnitInvisible(u, Player(1)) then
        set s = s + 1
    endif
    if IsUnitVisible(u, Player(1)) then
        set s = s + 2
    endif
    if IsUnitLoaded(u) then
        set s = s + 4
    endif
    if IsUnitHidden(u) then
        set s = s + 8
    endif
    if GetWidgetLife(u) < 0.405 then
        set s = s + 16
    endif
    return s
endfunction

function UC_Order takes nothing returns nothing
    local unit u = GetTriggerUnit()
    if u == uc_zep or u == uc_kodo or u == uc_cargo or u == uc_archer then
        call Preload("PROBE t=" + I2S(uc_tick) + " " + GetObjectName(GetUnitTypeId(u)) + " order " + OrderId2String(GetIssuedOrderId()))
    endif
    set u = null
endfunction

function UC_Tick takes nothing returns nothing
    local integer i = 0
    local integer s
    set uc_tick = uc_tick + 1
    loop
        exitwhen i >= uc_n
        set s = UC_State(uc_u[i])
        if s != uc_last[i] then
            call Preload("PROBE t=" + I2S(uc_tick) + " " + uc_name[i] + " invis=" + I2S(ModuloInteger(s, 2)) + " vis=" + I2S(ModuloInteger(s / 2, 2)) + " loaded=" + I2S(ModuloInteger(s / 4, 2)) + " hidden=" + I2S(ModuloInteger(s / 8, 2)) + " dead=" + I2S(s / 16))
            set uc_last[i] = s
        endif
        set i = i + 1
    endloop
    if ModuloInteger(uc_tick, 10) == 0 and uc_tick <= 300 then
        call Preload("PROBE t=" + I2S(uc_tick) + " meal life=" + I2S(R2I(GetWidgetLife(uc_meal) + 0.5)) + " kodo Bdig=" + I2S(GetUnitAbilityLevel(uc_kodo, 'Bdig')) + " meal Bdvv=" + I2S(GetUnitAbilityLevel(uc_meal, 'Bdvv')) + " cargo x=" + I2S(R2I(GetUnitX(uc_cargo) - GetUnitX(uc_zep))))
    endif
    if uc_tick == 10 then
        call IssueTargetOrder(uc_sorc, "invisibility", uc_u[0])
        call IssueImmediateOrder(uc_fiend, "burrow")
        call IssuePointOrder(uc_wd, "evileye", GetUnitX(uc_wd), GetUnitY(uc_wd) + 100.0)
        call IssueTargetOrder(uc_kodo, "devour", uc_meal)
        call IssueTargetOrder(uc_zep, "load", uc_cargo)
    elseif uc_tick == 60 then
        call IssuePointOrder(uc_archer, "move", GetUnitX(uc_archer) + 2000.0, GetUnitY(uc_archer))
    elseif uc_tick == 80 then
        call IssuePointOrder(uc_zep, "unloadall", GetUnitX(uc_zep), GetUnitY(uc_zep))
    elseif uc_tick >= 600 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-stealth-cargo.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UC_Fiend takes real x, real y returns unit
    local unit u = CreateUnit(Player(0), 'ucry', x, y, 0.0)
    call SetUnitAcquireRange(u, 0.0)
    call IssueImmediateOrder(u, "burrow")
    return u
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call SetTimeOfDayScale(0.0)
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, Rect(-8000.0, -8000.0, 8000.0, 8000.0), true, false))
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(1), 'Rowd', 2)
    set uc_sorc = CreateUnit(Player(0), 'hsor', -2800.0, -2600.0, 0.0)
    set u = CreateUnit(Player(0), 'hfoo', -2600.0, -2600.0, 0.0)
    call SetUnitAcquireRange(u, 0.0)
    call UC_Watch("invis-footman", u)
    set uc_archer = CreateUnit(Player(0), 'earc', -1400.0, -2600.0, 0.0)
    call UC_Watch("archer", uc_archer)
    set uc_fiend = CreateUnit(Player(0), 'ucry', 0.0, -2600.0, 0.0)
    call SetUnitAcquireRange(uc_fiend, 0.0)
    call UC_Watch("fiend-burrow", uc_fiend)
    set uc_wd = CreateUnit(Player(1), 'odoc', -2500.0, 1000.0, 0.0)
    call SetUnitAcquireRange(uc_wd, 0.0)
    call UC_Watch("fiend-600", UC_Fiend(-2500.0 + 600.0, 1100.0))
    call UC_Watch("fiend-850", UC_Fiend(-2500.0, 1100.0 + 850.0))
    call UC_Watch("fiend-1000", UC_Fiend(-2500.0 - 1000.0, 1100.0))
    call UC_Watch("fiend-1300", UC_Fiend(-2500.0, 1100.0 - 1300.0))
    set u = CreateUnit(Player(0), 'ushd', 1400.0, -2600.0, 0.0)
    call SetUnitAcquireRange(u, 0.0)
    call UC_Watch("shade", u)
    set uc_kodo = CreateUnit(Player(0), 'okod', 2000.0, 1500.0, 0.0)
    call SetUnitAcquireRange(uc_kodo, 0.0)
    set uc_meal = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', 2250.0, 1500.0, 180.0)
    call SetWidgetLife(uc_meal, 60.0)
    call UC_Watch("meal", uc_meal)
    set uc_zep = CreateUnit(Player(0), 'nzep', 2000.0, -1000.0, 0.0)
    set uc_cargo = CreateUnit(Player(0), 'hfoo', 2350.0, -1000.0, 180.0)
    call SetUnitAcquireRange(uc_cargo, 0.0)
    call UC_Watch("cargo", uc_cargo)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function UC_Order)
    call TimerStart(CreateTimer(), 0.1, true, function UC_Tick)
    set u = null
endfunction
