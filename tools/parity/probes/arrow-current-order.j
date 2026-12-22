// #3323: toggle-current-order.j (#1856) for an orb's arrows: what an arrow's on or off order does to the unit's own order.
// Lost Temple's centre creeps are removed first. Player 0 Destroyers with 300 mana, Orb of Annihilation on from birth:
// p1 idle, unflamingattack at 0.5 s; p2 beside a paused Player 1 Footman 300 east, which it takes on itself,
// unflamingattack at 1.5 s; p3 walks 1200 north from 0.5 s, unflamingattack at 1.0 s, flamingattack at 2.0 s; p4 ordered
// at 0.5 s to attack a paused Player 1 Footman 300 east of it, unflamingattack at 1.5 s, flamingattack at 5.0 s. A Heal
// that is switched stops the unit and holds it, so p5 repeats p4 with Black Arrow on a Dark Ranger (blackarrowon at 1.5 s).
// "PROBE api <ms> <unit> <order>=<answer> now=<current order>" gives each answer, "PROBE ev <ms> <unit> <id>
// cur=<current order inside the event>" every issued order event of a Player 0 unit, and rows every 0.25 s until 8 s
// "PROBE t=<ms> p1=<order> p2=<order> p3=<order>/<y> p4=<order> p5=<order>"; "PROBE hurt <ms> <Footman>" each second in
// which the Footman of p2, p4 or p5 lost life.
// globals
//     unit array probe_p
//     unit array probe_e
//     real array probe_life
//     integer probe_ms = 0
// endglobals

function Probe_Name takes unit u returns string
    local integer i = 1
    loop
        exitwhen i > 5
        if probe_p[i] == u then
            return "p" + I2S(i)
        endif
        set i = i + 1
    endloop
    return "p?"
endfunction

function Probe_Event takes nothing returns nothing
    local unit u = GetTriggerUnit()
    call Preload("PROBE ev " + I2S(probe_ms) + " " + Probe_Name(u) + " " + I2S(GetIssuedOrderId()) + " cur=" + I2S(GetUnitCurrentOrder(u)))
    set u = null
endfunction

function Probe_Order takes integer i, string order returns nothing
    local string s = "0"
    if IssueImmediateOrder(probe_p[i], order) then
        set s = "1"
    endif
    call Preload("PROBE api " + I2S(probe_ms) + " p" + I2S(i) + " " + order + "=" + s + " now=" + I2S(GetUnitCurrentOrder(probe_p[i])))
endfunction

function Probe_Hurt takes integer i returns nothing
    if GetWidgetLife(probe_e[i]) < probe_life[i] - 1.0 then
        call Preload("PROBE hurt " + I2S(probe_ms) + " e" + I2S(i))
    endif
    set probe_life[i] = GetWidgetLife(probe_e[i])
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_ms = probe_ms + 250
    if probe_ms == 500 then
        call Probe_Order(1, "unflamingattack")
        call IssuePointOrder(probe_p[3], "move", 600.0, 800.0)
        call IssueTargetOrder(probe_p[4], "attack", probe_e[4])
        call IssueTargetOrder(probe_p[5], "attack", probe_e[5])
    elseif probe_ms == 1000 then
        call Probe_Order(3, "unflamingattack")
    elseif probe_ms == 1500 then
        call Probe_Order(2, "unflamingattack")
        call Probe_Order(4, "unflamingattack")
        call Probe_Order(5, "blackarrowon")
    elseif probe_ms == 2000 then
        call Probe_Order(3, "flamingattack")
    elseif probe_ms == 5000 then
        call Probe_Order(4, "flamingattack")
        call Probe_Order(5, "blackarrowoff")
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " p1=" + I2S(GetUnitCurrentOrder(probe_p[1])) + " p2=" + I2S(GetUnitCurrentOrder(probe_p[2])) + " p3=" + I2S(GetUnitCurrentOrder(probe_p[3])) + "/" + I2S(R2I(GetUnitY(probe_p[3]) / 50.0) * 50) + " p4=" + I2S(GetUnitCurrentOrder(probe_p[4])) + " p5=" + I2S(GetUnitCurrentOrder(probe_p[5])))
    if ModuloInteger(probe_ms, 1000) == 0 then
        call Probe_Hurt(2)
        call Probe_Hurt(4)
        call Probe_Hurt(5)
    endif
    if probe_ms >= 8000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("arrow-current-order.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Foe takes integer i, real x, real y returns nothing
    set probe_e[i] = CreateUnit(Player(1), 'hfoo', x, y, 180.0)
    call SetUnitState(probe_e[i], UNIT_STATE_LIFE, 420.0)
    call PauseUnit(probe_e[i], true)
    set probe_life[i] = 420.0
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
    local integer i = 1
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
    set probe_p[1] = CreateUnit(Player(0), 'ubsp', -1600.0, 0.0, 90.0)
    set probe_p[2] = CreateUnit(Player(0), 'ubsp', -800.0, 0.0, 0.0)
    set probe_p[3] = CreateUnit(Player(0), 'ubsp', 600.0, -400.0, 90.0)
    set probe_p[4] = CreateUnit(Player(0), 'ubsp', 1600.0, 0.0, 0.0)
    set probe_p[5] = CreateUnit(Player(0), 'Nbrn', 0.0, -1600.0, 0.0)
    call SelectHeroSkill(probe_p[5], 'ANba')
    loop
        exitwhen i > 5
        call SetUnitState(probe_p[i], UNIT_STATE_MANA, 300.0)
        set i = i + 1
    endloop
    call Probe_Foe(2, -500.0, 0.0)
    call Probe_Foe(4, 1900.0, 0.0)
    call Probe_Foe(5, 300.0, -1600.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_Event)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction
