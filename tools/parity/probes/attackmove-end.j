// #1600, #1601: where a scripted attack-move ends against a move to the same point, in open ground with no enemy near.
// Lost Temple's centre creeps are removed first. Armed Player 0 Footmen at y=0 facing north, ordered at 0.5 s:
// a1 "attack" 300 north, m1 "move" 300 north, a2 "attack" 800 north, m2 "move" 800 north, a3 "attack" 400 east, m3
// "move" 400 east. Rows every 0.25 s until 5 s: "PROBE t=<ms> <name>=<distance from its point>/<order>"; "PROBE at"
// rows give the end positions.
// globals
//     unit array probe_u
//     real array probe_px
//     real array probe_py
//     integer probe_ms = 0
// endglobals

function Probe_Unit takes integer n, real x, real px, real py returns nothing
    set probe_u[n] = CreateUnit(Player(0), 'hfoo', x, 0.0, 90.0)
    set probe_px[n] = px
    set probe_py[n] = py
endfunction

function Probe_Left takes integer n returns string
    local real dx = GetUnitX(probe_u[n]) - probe_px[n]
    local real dy = GetUnitY(probe_u[n]) - probe_py[n]
    return I2S(R2I(SquareRoot(dx * dx + dy * dy))) + "/" + I2S(GetUnitCurrentOrder(probe_u[n]))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer n = 1
    set probe_ms = probe_ms + 250
    if probe_ms == 500 then
        loop
            exitwhen n > 6
            if n == 1 or n == 3 or n == 5 then
                call IssuePointOrder(probe_u[n], "attack", probe_px[n], probe_py[n])
            else
                call IssuePointOrder(probe_u[n], "move", probe_px[n], probe_py[n])
            endif
            set n = n + 1
        endloop
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " a1=" + Probe_Left(1) + " m1=" + Probe_Left(2) + " a2=" + Probe_Left(3) + " m2=" + Probe_Left(4) + " a3=" + Probe_Left(5) + " m3=" + Probe_Left(6))
    if probe_ms >= 5000 then
        set n = 1
        loop
            exitwhen n > 6
            call Preload("PROBE at " + I2S(n) + "=" + I2S(R2I(GetUnitX(probe_u[n]))) + "," + I2S(R2I(GetUnitY(probe_u[n]))))
            set n = n + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("attackmove-end.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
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
    call Probe_Unit(1, -1600.0, -1600.0, 300.0)
    call Probe_Unit(2, -1200.0, -1200.0, 300.0)
    call Probe_Unit(3, -800.0, -800.0, 800.0)
    call Probe_Unit(4, -400.0, -400.0, 800.0)
    call Probe_Unit(5, 600.0, 1000.0, 0.0)
    call Probe_Unit(6, 1600.0, 2000.0, 0.0)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction
