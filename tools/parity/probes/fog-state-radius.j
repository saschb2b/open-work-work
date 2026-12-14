// The radius forms fog-modifier-radius.j leaves out (#1401 follow-up): direct SetFogStateRadius (visible and fogged),
// CreateFogModifierRadiusLoc and a started FOGGED CreateFogModifierRadius. Each circle has its own slot, 2560 apart,
// at the slot's corner plus an offset; Player 0 has no units (the melee triggers are spliced out). From 1 s on, one
// circle a tick logs the centre of every 128-unit cell from slot-1024 to slot+1024, top row first:
// "PROBE c<n> <kind> r=<radius> o=<dx>,<dy> <row> <16 x V|F|M>".
// globals
//     real array probe_r
//     real array probe_dx
//     real array probe_dy
//     string array probe_kind
//     integer probe_count = 0
//     integer probe_next = -1
// endglobals

function Probe_State takes real x, real y returns string
    if IsVisibleToPlayer(x, y, Player(0)) then
        return "V"
    elseif IsFoggedToPlayer(x, y, Player(0)) then
        return "F"
    endif
    return "M"
endfunction

function Probe_SlotX takes integer n returns real
    return -5120.0 + 2560.0 * ModuloInteger(n, 5)
endfunction

function Probe_SlotY takes integer n returns real
    return -5120.0 + 2560.0 * (n / 5)
endfunction

function Probe_Add takes string kind, real r, real dx, real dy returns nothing
    local real x = Probe_SlotX(probe_count) + dx
    local real y = Probe_SlotY(probe_count) + dy
    set probe_kind[probe_count] = kind
    set probe_r[probe_count] = r
    set probe_dx[probe_count] = dx
    set probe_dy[probe_count] = dy
    if kind == "setvis" then
        call SetFogStateRadius(Player(0), FOG_OF_WAR_VISIBLE, x, y, r, true)
    elseif kind == "setfog" then
        call SetFogStateRadius(Player(0), FOG_OF_WAR_FOGGED, x, y, r, true)
    elseif kind == "loc" then
        call FogModifierStart(CreateFogModifierRadiusLoc(Player(0), FOG_OF_WAR_VISIBLE, Location(x, y), r, true, false))
    elseif kind == "modfog" then
        call FogModifierStart(CreateFogModifierRadius(Player(0), FOG_OF_WAR_FOGGED, x, y, r, true, false))
    endif
    set probe_count = probe_count + 1
endfunction

function Probe_Log takes integer n returns nothing
    local integer row = 7
    local integer i
    local string s
    local string head = "PROBE c" + I2S(n) + " " + probe_kind[n] + " r=" + I2S(R2I(probe_r[n])) + " o=" + I2S(R2I(probe_dx[n])) + "," + I2S(R2I(probe_dy[n]))
    loop
        exitwhen row < -8
        set s = ""
        set i = -8
        loop
            exitwhen i > 7
            set s = s + Probe_State(Probe_SlotX(n) + 64.0 + 128.0 * i, Probe_SlotY(n) + 64.0 + 128.0 * row)
            set i = i + 1
        endloop
        call Preload(head + " " + I2S(row) + " " + s)
        set row = row - 1
    endloop
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_next = probe_next + 1
    if probe_next < probe_count then
        call Probe_Log(probe_next)
    elseif probe_next == probe_count then
        call Preload("PROBE done S end")
        call PreloadGenEnd("fog-state-radius.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Arm takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Add("setvis", 100.0, 0.0, 0.0)
    call Probe_Add("setvis", 128.0, 0.0, 0.0)
    call Probe_Add("setvis", 256.0, 0.0, 0.0)
    call Probe_Add("setvis", 384.0, 0.0, 0.0)
    call Probe_Add("setvis", 512.0, 0.0, 0.0)
    call Probe_Add("setvis", 256.0, 37.0, 45.0)
    call Probe_Add("setvis", 448.0, 0.0, 0.0)
    call Probe_Add("setfog", 256.0, 0.0, 0.0)
    call Probe_Add("setfog", 512.0, 0.0, 0.0)
    call Probe_Add("loc", 256.0, 37.0, 45.0)
    call Probe_Add("loc", 512.0, 0.0, 0.0)
    call Probe_Add("modfog", 256.0, 0.0, 0.0)
    call Probe_Add("modfog", 512.0, 0.0, 0.0)
    call Probe_Add("modfog", 100.0, 0.0, 0.0)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Arm)
endfunction
