// TFT Lost Temple. Sample the day clock at each 50 ms expiry before and after a retarget (#2359).
// Also time a Moon Well's second cast (#2181) and the first heal after a Witch Doctor places a ward (#2172).
// globals
//     integer st_n = 0
//     unit st_w
//     unit st_d
//     unit st_f
//     unit st_b
// endglobals

function ST_Clock takes string tag returns nothing
    call Preload("PROBE " + tag + " n=" + I2S(st_n) + " tod=" + R2SW(GetFloatGameState(GAME_STATE_TIME_OF_DAY), 1, 6))
endfunction

function ST_Event takes nothing returns nothing
    call ST_Clock("event")
endfunction

function ST_Count takes nothing returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        if GetUnitTypeId(u) == 'ohwd' then
            set n = n + 1
        endif
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    return n
endfunction

function ST_Tick takes nothing returns nothing
    set st_n = st_n + 1
    if st_n == 10 then
        call IssueImmediateOrder(st_w, "rechargeon")
    elseif st_n == 20 then
        call IssuePointOrder(st_d, "healingward", GetUnitX(st_d), GetUnitY(st_d) + 200.0)
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
        call ST_Clock("set")
    endif
    call ST_Clock("tick")
    call Preload("PROBE n=" + I2S(st_n) + " well=" + R2S(GetUnitState(st_w, UNIT_STATE_MANA)) + " ward=" + R2S(GetWidgetLife(st_f)) + " buff=" + I2S(GetUnitAbilityLevel(st_f, 'Boar')) + " count=" + I2S(ST_Count()))
    if st_n == 60 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("support-timing.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterGameStateEvent(t, GAME_STATE_TIME_OF_DAY, GREATER_THAN, 17.906)
    call TriggerRegisterGameStateEvent(t, GAME_STATE_TIME_OF_DAY, LESS_THAN, 15.0)
    call TriggerAddAction(t, function ST_Event)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 17.9)
    call ST_Clock("set")
    call SetPlayerTechResearched(Player(0), 'Rowd', 2)
    set st_d = CreateUnit(Player(0), 'odoc', -2400.0, -2400.0, 90.0)
    call SetUnitState(st_d, UNIT_STATE_MANA, 300.0)
    set st_f = CreateUnit(Player(0), 'hfoo', -2400.0, -2050.0, 90.0)
    call SetWidgetLife(st_f, 100.0)
    set st_w = CreateUnit(Player(0), 'emow', 100.0, -2850.0, 270.0)
    call SetUnitState(st_w, UNIT_STATE_MANA, 100.0)
    set u = CreateUnit(Player(0), 'hfoo', 300.0, -3000.0, 90.0)
    call SetWidgetLife(u, 380.0)
    set st_b = CreateUnit(Player(0), 'uban', -100.0, -3000.0, 90.0)
    call SetUnitState(st_b, UNIT_STATE_MANA, 0.0)
    call TimerStart(CreateTimer(), 0.05, true, function ST_Tick)
endfunction
