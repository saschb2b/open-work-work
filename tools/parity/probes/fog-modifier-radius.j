// #1401: which cells a started VISIBLE CreateFogModifierRadius lights. Each circle has its own slot, 2560 apart, at
// the slot's corner plus an offset; Player 0 has no units (the melee triggers are spliced out). From 1 s on, one
// circle a tick logs the centre of every 128-unit cell from slot-1024 to slot+1024, top row first:
// "PROBE c<n> r=<radius> o=<dx>,<dy> <row> <16 x V|F|M>". Circle 0 starts at radius 512 and is stopped, destroyed
// and replaced by radius 256 at 1 s, so it shows what a swap leaves.
// globals
//     fogmodifier probe_swap = null
//     real array probe_r
//     real array probe_dx
//     real array probe_dy
//     integer probe_count = 0
//     integer probe_next = 0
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

function Probe_Add takes real r, real dx, real dy returns nothing
    set probe_r[probe_count] = r
    set probe_dx[probe_count] = dx
    set probe_dy[probe_count] = dy
    if probe_count > 0 then
        call FogModifierStart(CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, Probe_SlotX(probe_count) + dx, Probe_SlotY(probe_count) + dy, r, true, false))
    endif
    set probe_count = probe_count + 1
endfunction

function Probe_Log takes integer n returns nothing
    local integer row = 7
    local integer i
    local string s
    local string head = "PROBE c" + I2S(n) + " r=" + I2S(R2I(probe_r[n])) + " o=" + I2S(R2I(probe_dx[n])) + "," + I2S(R2I(probe_dy[n]))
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
        call Probe_Log(0)
        call Preload("PROBE done S end")
        call PreloadGenEnd("fog-modifier-radius.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Swap takes nothing returns nothing
    call FogModifierStop(probe_swap)
    call DestroyFogModifier(probe_swap)
    set probe_r[0] = 256.0
    set probe_swap = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, Probe_SlotX(0), Probe_SlotY(0), 256.0, true, false)
    call FogModifierStart(probe_swap)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Add(512.0, 0.0, 0.0)
    set probe_swap = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, Probe_SlotX(0), Probe_SlotY(0), 512.0, true, false)
    call FogModifierStart(probe_swap)
    call Probe_Add(64.0, 0.0, 0.0)
    call Probe_Add(100.0, 0.0, 0.0)
    call Probe_Add(128.0, 0.0, 0.0)
    call Probe_Add(160.0, 0.0, 0.0)
    call Probe_Add(192.0, 0.0, 0.0)
    call Probe_Add(256.0, 0.0, 0.0)
    call Probe_Add(300.0, 0.0, 0.0)
    call Probe_Add(320.0, 0.0, 0.0)
    call Probe_Add(384.0, 0.0, 0.0)
    call Probe_Add(448.0, 0.0, 0.0)
    call Probe_Add(512.0, 0.0, 0.0)
    call Probe_Add(640.0, 0.0, 0.0)
    call Probe_Add(768.0, 0.0, 0.0)
    call Probe_Add(256.0, 64.0, 64.0)
    call Probe_Add(256.0, 37.0, 45.0)
    call Probe_Add(256.0, 100.0, 20.0)
    call Probe_Add(512.0, 64.0, 64.0)
    call Probe_Add(512.0, 37.0, 45.0)
    call Probe_Add(384.0, 64.0, 0.0)
    call Probe_Add(128.0, 64.0, 64.0)
    call Probe_Add(192.0, 64.0, 64.0)
    call Probe_Add(300.0, 37.0, 45.0)
    call Probe_Add(256.0, -37.0, -45.0)
    call Probe_Add(896.0, 0.0, 0.0)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Swap)
endfunction
