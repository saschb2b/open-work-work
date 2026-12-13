//===========================================================================
// PROBE (issue #900): what 1.29.2's SetUnitMoveSpeed does with a speed outside MiscGame's MinUnitSpeed..MaxUnitSpeed
// (150..400 for a Frozen Throne map; a Footman's own is 270). Ten Footmen of player 0 on Lost Temple's open lane, 90
// apart across, facing east; each gets one speed (0, 50, 100, 149, 200, 270, 400, 450, 522, 600), logs what
// GetUnitMoveSpeed and GetUnitDefaultMoveSpeed read, and walks east. Each logs the distance it walked in the second
// from 0.5 s to 1.5 s after the order, rounded to 5. `python3 tools/oww.py parity
// tools/parity/probes/set-unit-move-speed.j --record` splices it into (4)LostTemple.w3m. The results are in
// docs/games/warcraft-3/unit-stat-modifiers.md, "Movement speed and its limits".
//
// globals
//     unit array probe_units
//     real array probe_x
//     real array probe_speed
// endglobals
//===========================================================================
function Probe_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_Measure takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 10
        call Probe_Log("set=" + I2S(R2I(probe_speed[i])) + " walked=" + I2S(R2I((GetUnitX(probe_units[i]) - probe_x[i]) / 5.0 + 0.5) * 5))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("set-unit-move-speed.txt")
endfunction

function Probe_Mark takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 10
        set probe_x[i] = GetUnitX(probe_units[i])
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Measure)
endfunction

function Probe_Scene takes nothing returns nothing
    local integer i = 0
    set probe_speed[0] = 0.0
    set probe_speed[1] = 50.0
    set probe_speed[2] = 100.0
    set probe_speed[3] = 149.0
    set probe_speed[4] = 200.0
    set probe_speed[5] = 270.0
    set probe_speed[6] = 400.0
    set probe_speed[7] = 450.0
    set probe_speed[8] = 522.0
    set probe_speed[9] = 600.0
    loop
        exitwhen i >= 10
        set probe_units[i] = CreateUnit(Player(0), 'hfoo', -2900.0, -3300.0 + 90.0 * i, 0.0)
        call SetUnitMoveSpeed(probe_units[i], probe_speed[i])
        call Probe_Log("set=" + I2S(R2I(probe_speed[i])) + " get=" + I2S(R2I(GetUnitMoveSpeed(probe_units[i]) + 0.5)) + " default=" + I2S(R2I(GetUnitDefaultMoveSpeed(probe_units[i]) + 0.5)))
        call IssuePointOrder(probe_units[i], "move", 2000.0, -3300.0 + 90.0 * i)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Mark)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call TimerStart(CreateTimer(), 3.0, false, function Probe_Scene)
endfunction
