// #1856: what GetUnitCurrentOrder reads after an autocast spell's on/off order ("healoff"), which the engine kept as the
// unit's current order until it stood. Lost Temple's centre creeps are removed first. Player 0 Priests, Heal on from
// birth: p1 idle, healoff at 0.5 s; p2 beside a paused Player 1 Footman 100 east, which it takes on itself, healoff at
// 1.5 s; p3 walks 1200 north from 0.5 s, healoff at 1.0 s, healon at 2.0 s; p4 ordered at 0.5 s to attack a paused
// Player 1 Footman 100 east of it, healoff at 1.5 s. "PROBE api <ms> <unit> <order>=<answer> now=<current order>"
// gives each answer, "PROBE ev <ms> <unit> <id> cur=<current order inside the event>" every issued order event of a
// Player 0 unit, and rows every 0.25 s until 4 s "PROBE t=<ms> p1=<order> p2=<order> p3=<order>/<y> e=<life>
// p4=<order> e4=<life>".
// globals
//     unit probe_p1 = null
//     unit probe_p2 = null
//     unit probe_p3 = null
//     unit probe_p4 = null
//     unit probe_e = null
//     unit probe_e4 = null
//     integer probe_ms = 0
// endglobals

function Probe_Name takes unit u returns string
    if u == probe_p1 then
        return "p1"
    elseif u == probe_p2 then
        return "p2"
    elseif u == probe_p4 then
        return "p4"
    endif
    return "p3"
endfunction

function Probe_Event takes nothing returns nothing
    local unit u = GetTriggerUnit()
    call Preload("PROBE ev " + I2S(probe_ms) + " " + Probe_Name(u) + " " + I2S(GetIssuedOrderId()) + " cur=" + I2S(GetUnitCurrentOrder(u)))
endfunction

function Probe_Order takes unit u, string order returns nothing
    local string s = "0"
    if IssueImmediateOrder(u, order) then
        set s = "1"
    endif
    call Preload("PROBE api " + I2S(probe_ms) + " " + Probe_Name(u) + " " + order + "=" + s + " now=" + I2S(GetUnitCurrentOrder(u)))
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_ms = probe_ms + 250
    if probe_ms == 500 then
        call Probe_Order(probe_p1, "healoff")
        call IssuePointOrder(probe_p3, "move", 600.0, 800.0)
        call IssueTargetOrder(probe_p4, "attack", probe_e4)
    elseif probe_ms == 1000 then
        call Probe_Order(probe_p3, "healoff")
    elseif probe_ms == 1500 then
        call Probe_Order(probe_p2, "healoff")
        call Probe_Order(probe_p4, "healoff")
    elseif probe_ms == 2000 then
        call Probe_Order(probe_p3, "healon")
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " p1=" + I2S(GetUnitCurrentOrder(probe_p1)) + " p2=" + I2S(GetUnitCurrentOrder(probe_p2)) + " p3=" + I2S(GetUnitCurrentOrder(probe_p3)) + "/" + I2S(R2I(GetUnitY(probe_p3))) + " e=" + I2S(R2I(GetWidgetLife(probe_e))) + " p4=" + I2S(GetUnitCurrentOrder(probe_p4)) + " e4=" + I2S(R2I(GetWidgetLife(probe_e4))))
    if probe_ms >= 4000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("toggle-current-order.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    set probe_p1 = CreateUnit(Player(0), 'hmpr', -1600.0, 0.0, 90.0)
    set probe_p2 = CreateUnit(Player(0), 'hmpr', -800.0, 0.0, 0.0)
    set probe_p3 = CreateUnit(Player(0), 'hmpr', 600.0, -400.0, 90.0)
    set probe_e = CreateUnit(Player(1), 'hfoo', -700.0, 0.0, 180.0)
    call PauseUnit(probe_e, true)
    set probe_p4 = CreateUnit(Player(0), 'hmpr', 1600.0, 0.0, 0.0)
    set probe_e4 = CreateUnit(Player(1), 'hfoo', 1700.0, 0.0, 180.0)
    call PauseUnit(probe_e4, true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_Event)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction
