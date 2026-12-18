// Crowd stream: where Footmen made one by one and sent one after another to one point stand once they have arrived.
// Lost Temple's open lane (y -2880): 24 Footmen of Player 0, one every 0.6 s at (-3400, -2880), each ordered to
// (-1800, -2880) as it is made, first with "attack", then the same with "move". Nobody else is near. Lines:
// "PROBE <order> P <i> <x> <y> <current order>" for every Footman 12 s after the last one was made.
// `python3 tools/oww.py parity crowd-stream --record` splices it into (4)LostTemple.w3m. The stream packs round the
// point in 1.29.2; Open Work Work's attack-moves queued behind the arrived ones in a single file (#2888). See
// docs/games/warcraft-3/crowd-stream.md.
// globals
// unit array stream_units
// integer stream_made = 0
// string stream_order = "attack"
// endglobals

function Stream_Log takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 24
        call Preload("PROBE " + stream_order + " P " + I2S(i) + " " + I2S(R2I(GetUnitX(stream_units[i]))) + " " + I2S(R2I(GetUnitY(stream_units[i]))) + " " + I2S(GetUnitCurrentOrder(stream_units[i])))
        call RemoveUnit(stream_units[i])
        set i = i + 1
    endloop
    if stream_order == "move" then
        call Preload("PROBE done S end")
        call PreloadGenEnd("crowd-stream.txt")
        return
    endif
    set stream_order = "move"
    set stream_made = 0
    call ExecuteFunc("Stream_Start")
endfunction

function Stream_Make takes nothing returns nothing
    set stream_units[stream_made] = CreateUnit(Player(0), 'hfoo', -3400.0, -2880.0, 0.0)
    call IssuePointOrder(stream_units[stream_made], stream_order, -1800.0, -2880.0)
    set stream_made = stream_made + 1
    if stream_made >= 24 then
        call PauseTimer(GetExpiredTimer())
        call TimerStart(CreateTimer(), 12.0, false, function Stream_Log)
    endif
endfunction

function Stream_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.6, true, function Stream_Make)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Stream_Start()
endfunction
