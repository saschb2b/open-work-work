// Crowd melee with every Footman ordered: crowd-melee.j's two blocks of 24, but each block gets its attack-move in two
// GroupPointOrder calls of 12 (a group order reaches 12 units, so crowd-melee.j's back halves stand until a fight
// reaches them). Same trace lines. `python3 tools/oww.py parity tools/parity/probes/crowd-melee-all.j --record`
// splices it into (4)LostTemple.w3m; tools/parity/crowd_metrics.py reads the trace. See
// docs/games/warcraft-3/crowd-melee.md.
// globals
// unit array crowd_units
// integer crowd_tick = 0
// endglobals

function Crowd_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= 48
        if crowd_units[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Crowd_Swing takes nothing returns nothing
    local integer i = Crowd_Index(GetAttacker())
    if i >= 0 then
        call Preload("PROBE " + I2S(crowd_tick) + " A " + I2S(i))
    endif
endfunction

function Crowd_Tick takes nothing returns nothing
    local integer i = 0
    set crowd_tick = crowd_tick + 1
    loop
        exitwhen i >= 48
        call SetWidgetLife(crowd_units[i], 420.0)
        call Preload("PROBE " + I2S(crowd_tick) + " P " + I2S(i) + " " + I2S(R2I(GetUnitX(crowd_units[i]))) + " " + I2S(R2I(GetUnitY(crowd_units[i]))))
        set i = i + 1
    endloop
    if crowd_tick >= 250 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("crowd-melee-all.txt")
    endif
endfunction

function Crowd_Block takes player p, integer first, real x, real face, group g returns nothing
    local integer i = 0
    loop
        exitwhen i >= 24
        set crowd_units[first + i] = CreateUnit(p, 'hfoo', x + (i / 4 - 2.5) * 72.0, -2880.0 + (ModuloInteger(i, 4) - 1.5) * 72.0, face)
        call GroupAddUnit(g, crowd_units[first + i])
        set i = i + 1
    endloop
endfunction

function Crowd_Order takes nothing returns nothing
    local group array g
    local integer i = 0
    loop
        exitwhen i >= 4
        set g[i] = CreateGroup()
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= 48
        call GroupAddUnit(g[i / 12], crowd_units[i])
        set i = i + 1
    endloop
    call GroupPointOrder(g[0], "attack", -1600.0, -2880.0)
    call GroupPointOrder(g[1], "attack", -1600.0, -2880.0)
    call GroupPointOrder(g[2], "attack", -3400.0, -2880.0)
    call GroupPointOrder(g[3], "attack", -3400.0, -2880.0)
    call TimerStart(CreateTimer(), 0.1, true, function Crowd_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call Crowd_Block(Player(0), 0, -3400.0, 0.0, g)
    call Crowd_Block(Player(1), 24, -1600.0, 180.0, g)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Crowd_Swing)
    call TimerStart(CreateTimer(), 1.0, false, function Crowd_Order)
endfunction
