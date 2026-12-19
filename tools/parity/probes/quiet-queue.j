// #1916: food, gold and the training queue with nothing near that fights. Every unit of Lost Temple is removed first.
// Player 0 gets a Town Hall and two Barracks. In one frame the first Barracks gets three Footmen and the second eight,
// one more than its seven slots. Rows: each order's answer with food and gold after it, then food, gold, the Footmen
// out, and both Barracks' life every 5 s from 7.5 s on, so that no row falls on a completion (20 s a Footman).
// globals
//     unit qq_a = null
//     unit qq_b = null
//     timer qq_clock = CreateTimer()
//     integer qq_row = 0
//     integer qq_out = 0
// endglobals
function QQ_State takes nothing returns string
    return " food " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)) + " cap " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP)) + " gold " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD))
endfunction
function QQ_Order takes unit u, string name returns nothing
    if IssueImmediateOrderById(u, 'hfoo') then
        call Preload("PROBE order " + name + " taken" + QQ_State())
    else
        call Preload("PROBE order " + name + " refused" + QQ_State())
    endif
endfunction
function QQ_Trained takes nothing returns nothing
    set qq_out = qq_out + 1
endfunction
function QQ_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function QQ_Tick takes nothing returns nothing
    set qq_row = qq_row + 1
    call Preload("PROBE row " + I2S(qq_row) + " out " + I2S(qq_out) + QQ_State() + " life " + I2S(R2I(GetWidgetLife(qq_a))) + " " + I2S(R2I(GetWidgetLife(qq_b))))
    if qq_row == 17 then
        call PauseTimer(qq_clock)
        call Preload("PROBE done S end")
        call PreloadGenEnd("quiet-queue.txt")
    endif
endfunction
function QQ_Clock takes nothing returns nothing
    call TimerStart(qq_clock, 5, true, function QQ_Tick)
endfunction
function QQ_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)
    call TriggerAddAction(t, function QQ_Trained)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call CreateUnit(Player(0), 'htow', -6848, -2432, 0)
    set qq_a = CreateUnit(Player(0), 'hbar', -6272, -3072, 0)
    set qq_b = CreateUnit(Player(0), 'hbar', -5632, -3072, 0)
    loop
        exitwhen i == 3
        call QQ_Order(qq_a, "a")
        set i = i + 1
    endloop
    loop
        exitwhen i == 11
        call QQ_Order(qq_b, "b")
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 2.5, false, function QQ_Clock)
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function QQ_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 2, false, function QQ_Start)
endfunction
