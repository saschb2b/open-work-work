// #1972: which build orders 1.29.2 refuses. Player 0 (Human, 5000/5000) on Lost Temple, neutral hostiles removed.
// Part A: IssueBuildOrderById for a Farm at 15 spots north of the base, first unexplored (black mask on), then
// explored but fogged (a FOGGED modifier over the map), then visible (mask and fog off); "x t phase dx,dy ret masked
// fogged gold". Part B, mask and fog off: a Barracks and a
// Farm at a 5 x 5 grid (64 apart) around start + (500, 900) and start + (192, -832), where 1.29.2 refused Barracks;
// "b t type dx dy ret". Each accepted order is stopped at once, which gives its cost back.
// globals
//     timer probe_clock = null
//     unit probe_pea = null
//     integer probe_tick = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_Try takes integer id, real x, real y returns string
    local boolean ok = IssueBuildOrderById(probe_pea, id, x, y)
    call IssueImmediateOrder(probe_pea, "stop")
    return Probe_B(ok)
endfunction

function Probe_X takes string name, real dx, real dy returns nothing
    local real x = GetStartLocationX(0) + dx
    local real y = GetStartLocationY(0) + dy
    call Preload("PROBE x " + Probe_T() + " " + name + " ret=" + Probe_Try('hhou', x, y) + " masked=" + Probe_B(IsMaskedToPlayer(x, y, Player(0))) + " fogged=" + Probe_B(IsFoggedToPlayer(x, y, Player(0))) + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)))
endfunction

function Probe_Grid takes integer id, string name, real cx, real cy returns nothing
    local integer i = -2
    local integer j
    loop
        exitwhen i > 2
        set j = -2
        loop
            exitwhen j > 2
            call Preload("PROBE b " + Probe_T() + " " + name + " " + I2S(R2I(cx)) + "," + I2S(R2I(cy)) + " d=" + I2S(i * 64) + "," + I2S(j * 64) + " ret=" + Probe_Try(id, GetStartLocationX(0) + cx + i * 64.0, GetStartLocationY(0) + cy + j * 64.0))
            set j = j + 1
        endloop
        set i = i + 1
    endloop
endfunction

function Probe_Spots takes string phase returns nothing
    local integer i = -2
    local integer j
    loop
        exitwhen i > 2
        set j = 0
        loop
            exitwhen j > 2
            call Probe_X(phase + " " + I2S(i * 600) + "," + I2S(1800 + j * 600), i * 600.0, 1800.0 + j * 600.0)
            set j = j + 1
        endloop
        set i = i + 1
    endloop
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_tick = probe_tick + 1
    if probe_tick == 20 then
        call Probe_X("near", 0.0, 600.0)
        call Probe_Spots("masked")
    elseif probe_tick == 30 then
        call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, GetWorldBounds(), true, false))
    elseif probe_tick == 40 then
        call Probe_Spots("fogged")
    elseif probe_tick == 70 then
        call FogMaskEnable(false)
        call FogEnable(false)
        call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    elseif probe_tick == 80 then
        call Probe_Spots("visible")
        call Probe_Grid('hbar', "hbar", 500.0, 900.0)
        call Probe_Grid('hhou', "hhou", 500.0, 900.0)
    elseif probe_tick == 90 then
        call Probe_Grid('hbar', "hbar", 192.0, -832.0)
        call Probe_Grid('hhou', "hhou", 192.0, -832.0)
    elseif probe_tick == 110 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("build-explore.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call CreateUnit(Player(0), 'htow', x, y, 270.0)
    set probe_pea = CreateUnit(Player(0), 'hpea', x, y - 350.0, 270.0)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction
