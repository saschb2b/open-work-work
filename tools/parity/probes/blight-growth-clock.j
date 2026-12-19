//===========================================================================
// PROBE (issue #2726): how far a Blight Growth structure's Blight reaches when a script looks between two server
// frames, the same script in 1.29.2 and in Open Work Work (docs/games/warcraft-3/blight.md#the-steps-of-a-frame).
//   python3 tools/oww.py parity blight-growth-clock --ensure
// One trial every 1.53 s, so trials start off the 0.1 s frames. Each makes a structure, looks after a delay of 0.07 to
// 0.75 s, takes the structure away and asks for a Ziggurat 544 west of it, which goes to the Blight it finds:
//   PROBE <mode> <delay ms> <west> <east> <south> <north>   cells of 32 from the structure to the first one whose
//                                                           Blight differs from the structure's own
//   PROBE B <dx> <dy>                                       the second structure's place, from the first
//   PROBE L <west> <east> <south> <north>                   0.2 s after the first one went
// Modes: Z a Ziggurat, P a paused one, K one killed instead of removed, F a Farm on a disc of Blight (Blight Dispel).
//
// globals
//         integer bgc_trial = -1
//         unit bgc_unit = null
//         string bgc_mode = ""
//         integer bgc_ms = 0
//         real bgc_x = 2560.0
//         real bgc_y = -2048.0
// endglobals
//===========================================================================
function Bgc_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Bgc_Edge takes real dx, real dy returns string
    local integer d = 0
    local boolean own = IsPointBlighted(bgc_x, bgc_y)
    loop
        set d = d + 1
        exitwhen d > 40 or IsPointBlighted(bgc_x + dx * 32.0 * d, bgc_y + dy * 32.0 * d) != own
    endloop
    return " " + I2S(d)
endfunction

function Bgc_Edges takes nothing returns string
    return Bgc_Edge(-1.0, 0.0) + Bgc_Edge(1.0, 0.0) + Bgc_Edge(0.0, -1.0) + Bgc_Edge(0.0, 1.0)
endfunction

function Bgc_Late takes nothing returns nothing
    call Bgc_Log("L" + Bgc_Edges())
    call SetBlight(Player(0), bgc_x, bgc_y, 2400.0, false)
    call DestroyTimer(GetExpiredTimer())
endfunction

function Bgc_Look takes nothing returns nothing
    local unit u
    call Bgc_Log(bgc_mode + " " + I2S(bgc_ms) + Bgc_Edges())
    if bgc_mode == "K" then
        call KillUnit(bgc_unit)
    else
        call RemoveUnit(bgc_unit)
    endif
    if bgc_mode != "F" then
        set u = CreateUnit(Player(0), 'uzig', bgc_x - 544.0, bgc_y, 270.0)
        call Bgc_Log("B " + I2S(R2I(GetUnitX(u) - bgc_x)) + " " + I2S(R2I(GetUnitY(u) - bgc_y)))
        call RemoveUnit(u)
    endif
    call DestroyTimer(GetExpiredTimer())
    call TimerStart(CreateTimer(), 0.2, false, function Bgc_Late)
endfunction

function Bgc_Delay takes integer i returns integer
    if i == 0 then
        return 70
    elseif i == 1 then
        return 80
    elseif i == 2 then
        return 150
    elseif i == 3 then
        return 160
    elseif i == 4 then
        return 170
    elseif i == 5 then
        return 310
    elseif i == 6 then
        return 330
    elseif i == 7 then
        return 450
    elseif i == 8 then
        return 480
    elseif i == 9 then
        return 500
    elseif i == 10 then
        return 620
    endif
    return 750
endfunction

function Bgc_Trial takes nothing returns nothing
    local integer m
    local integer id = 'uzig'
    set bgc_trial = bgc_trial + 1
    if bgc_trial >= 48 then
        call PauseTimer(GetExpiredTimer())
        call Bgc_Log("done S end")
        call PreloadGenEnd("blight-growth-clock.txt")
        return
    endif
    set m = bgc_trial / 12
    set bgc_ms = Bgc_Delay(ModuloInteger(bgc_trial, 12))
    set bgc_mode = SubString("ZPKF", m, m + 1)
    if m == 3 then
        set id = 'hhou'
        call SetBlight(Player(0), bgc_x, bgc_y, 1280.0, true)
    endif
    set bgc_unit = CreateUnit(Player(0), id, bgc_x, bgc_y, 270.0)
    if m == 1 then
        call PauseUnit(bgc_unit, true)
    endif
    call TimerStart(CreateTimer(), bgc_ms / 1000.0, false, function Bgc_Look)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call TimerStart(CreateTimer(), 1.53, true, function Bgc_Trial)
endfunction
