// PROBE (issue #1553): where a unit patrolling at a unit walks. One Footman of player 0 per case; at 1 s:
//   paused    IssueTargetOrder(u, "patrol", a paused own Footman 400 south)
//   moving    IssueTargetOrder(u, "patrol", an own Footman 400 south), the mate then ordered to move 1200 east
//   point     IssuePointOrder(u, "patrol", a point 400 south), the control: walks there and back
//   fpaused, fmoving   the paused and moving cases with IssueTargetOrder(u, "move", mate), a plain follow
// Logged every 0.25 s for 12 s: "NAME pos DX DY DIST T", the unit's offset from its start and its distance to the
// mate in whole units, and "NAME order N T" at every change of GetUnitCurrentOrder, T in hundredths of a second since
// the call.
// Run: tools/oww.py parity tools/parity/probes/patrol-unit-walk.j --record
// globals
//     unit array pw_unit
//     unit array pw_mate
//     string array pw_name
//     real array pw_x
//     real array pw_y
//     integer array pw_last
//     integer pw_count = 0
//     timer pw_clock = null
//     integer pw_ticks = 0
// endglobals

function Pw_Time takes nothing returns string
    return I2S(R2I(TimerGetElapsed(pw_clock) * 100.0 + 0.5))
endfunction

function Pw_Log takes integer i returns nothing
    local real dx = GetUnitX(pw_unit[i]) - pw_x[i]
    local real dy = GetUnitY(pw_unit[i]) - pw_y[i]
    local real mx = GetUnitX(pw_mate[i]) - GetUnitX(pw_unit[i])
    local real my = GetUnitY(pw_mate[i]) - GetUnitY(pw_unit[i])
    call Preload("PROBE " + pw_name[i] + " pos " + I2S(R2I(dx)) + " " + I2S(R2I(dy)) + " " + I2S(R2I(SquareRoot(mx * mx + my * my))) + " " + Pw_Time())
endfunction

function Pw_Tick takes nothing returns nothing
    local integer i = 0
    local integer o
    set pw_ticks = pw_ticks + 1
    loop
        exitwhen i >= pw_count
        set o = GetUnitCurrentOrder(pw_unit[i])
        if o != pw_last[i] then
            set pw_last[i] = o
            call Preload("PROBE " + pw_name[i] + " order " + I2S(o) + " " + Pw_Time())
        endif
        if ModuloInteger(pw_ticks, 25) == 0 then
            call Pw_Log(i)
        endif
        set i = i + 1
    endloop
    if pw_ticks == 1200 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("patrol-unit-walk.txt")
    endif
endfunction

function Pw_Go takes nothing returns nothing
    local integer i = 0
    call TimerStart(pw_clock, 1000.0, false, null)
    loop
        exitwhen i >= pw_count
        if pw_name[i] == "point" then
            call IssuePointOrder(pw_unit[i], "patrol", pw_x[i], pw_y[i] - 400.0)
        elseif pw_name[i] == "fpaused" or pw_name[i] == "fmoving" then
            call IssueTargetOrder(pw_unit[i], "move", pw_mate[i])
        else
            call IssueTargetOrder(pw_unit[i], "patrol", pw_mate[i])
        endif
        if pw_name[i] == "moving" or pw_name[i] == "fmoving" then
            call IssuePointOrder(pw_mate[i], "move", pw_x[i] + 1200.0, pw_y[i] - 400.0)
        endif
        set pw_last[i] = GetUnitCurrentOrder(pw_unit[i])
        call Preload("PROBE " + pw_name[i] + " order " + I2S(pw_last[i]) + " 0")
        call Pw_Log(i)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.01, true, function Pw_Tick)
endfunction

function Pw_Case takes string name returns nothing
    local integer i = pw_count
    set pw_x[i] = -3700.0 + 1600.0 * ModuloInteger(i, 3)
    set pw_y[i] = -2600.0 + 1200.0 * (i / 3)
    set pw_name[i] = name
    set pw_unit[i] = CreateUnit(Player(0), 'hfoo', pw_x[i], pw_y[i], 270.0)
    set pw_mate[i] = CreateUnit(Player(0), 'hfoo', pw_x[i], pw_y[i] - 400.0, 90.0)
    if name == "paused" or name == "fpaused" then
        call PauseUnit(pw_mate[i], true)
    endif
    set pw_count = pw_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set pw_clock = CreateTimer()
    call Pw_Case("paused")
    call Pw_Case("moving")
    call Pw_Case("point")
    call Pw_Case("fpaused")
    call Pw_Case("fmoving")
    call TimerStart(CreateTimer(), 1.0, false, function Pw_Go)
endfunction
