// #1624: what GetUnitCurrentOrder reads after holdposition and stop. Lost Temple's centre creeps are removed first.
// Player 0 Footmen: h1 idle, holdposition at 0.5 s; h2 walks 1200 north from 0.5 s, stop at 1.5 s; h3 walks 1200 north
// from 0.5 s, holdposition at 1.5 s; h4 holdposition at 0.5 s, then a Player 1 Footman e walks past it, 60 east, from
// 1 s. "PROBE api <ms> <unit> <order>=<answer> now=<current order>" gives each answer, "PROBE ev <ms> <unit> <id>
// cur=<current order inside the event>" every issued immediate order event of a Player 0 unit, and rows every 0.25 s
// until 4 s "PROBE t=<ms> h1=<order> h2=<order>/<y> h3=<order>/<y> h4=<order> e=<life>".
// globals
//     unit probe_h1 = null
//     unit probe_h2 = null
//     unit probe_h3 = null
//     unit probe_h4 = null
//     unit probe_e = null
//     integer probe_ms = 0
// endglobals

function Probe_Name takes unit u returns string
    if u == probe_h1 then
        return "h1"
    elseif u == probe_h2 then
        return "h2"
    elseif u == probe_h3 then
        return "h3"
    endif
    return "h4"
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
        call Probe_Order(probe_h1, "holdposition")
        call Probe_Order(probe_h4, "holdposition")
        call IssuePointOrder(probe_h2, "move", -1000.0, 800.0)
        call IssuePointOrder(probe_h3, "move", -400.0, 800.0)
    elseif probe_ms == 1000 then
        call IssuePointOrder(probe_e, "move", 860.0, 600.0)
    elseif probe_ms == 1500 then
        call Probe_Order(probe_h2, "stop")
        call Probe_Order(probe_h3, "holdposition")
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " h1=" + I2S(GetUnitCurrentOrder(probe_h1)) + " h2=" + I2S(GetUnitCurrentOrder(probe_h2)) + "/" + I2S(R2I(GetUnitY(probe_h2))) + " h3=" + I2S(GetUnitCurrentOrder(probe_h3)) + "/" + I2S(R2I(GetUnitY(probe_h3))) + " h4=" + I2S(GetUnitCurrentOrder(probe_h4)) + " e=" + I2S(R2I(GetWidgetLife(probe_e))))
    if probe_ms >= 4000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("hold-stop-order.txt")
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
    set probe_h1 = CreateUnit(Player(0), 'hfoo', -1600.0, 0.0, 90.0)
    set probe_h2 = CreateUnit(Player(0), 'hfoo', -1000.0, -400.0, 90.0)
    set probe_h3 = CreateUnit(Player(0), 'hfoo', -400.0, -400.0, 90.0)
    set probe_h4 = CreateUnit(Player(0), 'hfoo', 800.0, 0.0, 0.0)
    set probe_e = CreateUnit(Player(1), 'hfoo', 860.0, -600.0, 90.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Probe_Event)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction
