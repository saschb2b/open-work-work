// Which tiles Far Sight (AOfs, area 600 and 1800) and the Flare Gun (AIfa, area 1800) reveal. Heroes of Player 0 stand
// at the centre at midnight (sight 800), far from four targets near the corners; Player 0 has no other units (the
// melee triggers are spliced out). At 3 s, one target a tick logs the centre of every 128-unit cell from target-2048 to
// target+2048, top row first: "PROBE c<n> <kind> <row> <32 x V|F|M>".
// globals
//     real array probe_x
//     real array probe_y
//     string array probe_kind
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

function Probe_Log takes integer n returns nothing
    local integer row = 15
    local integer i
    local string s
    loop
        exitwhen row < -16
        set s = ""
        set i = -16
        loop
            exitwhen i > 15
            set s = s + Probe_State(probe_x[n] + 64.0 + 128.0 * i, probe_y[n] + 64.0 + 128.0 * row)
            set i = i + 1
        endloop
        call Preload("PROBE c" + I2S(n) + " " + probe_kind[n] + " " + I2S(row) + " " + s)
        set row = row - 1
    endloop
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_next = probe_next + 1
    if probe_next < 4 then
        call Probe_Log(probe_next)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("reveal-spells.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Arm takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function Probe_Tick)
endfunction

function Probe_Seer takes integer n, string kind, real x, real y, integer level returns nothing
    local unit u = CreateUnit(Player(0), 'Ofar', 64.0 * n, 0.0, 0.0)
    set probe_kind[n] = kind
    set probe_x[n] = x
    set probe_y[n] = y
    call SetHeroLevel(u, 3, false)
    call SelectHeroSkill(u, 'AOfs')
    if level > 1 then
        call SelectHeroSkill(u, 'AOfs')
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    if not IssuePointOrder(u, "farsight", x, y) then
        call Preload("PROBE c" + I2S(n) + " order refused")
    endif
endfunction

function Probe_Cast takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'Hpal', 192.0, 128.0, 0.0)
    call Probe_Seer(0, "farsight1", -3968.0, -3968.0, 1)
    call Probe_Seer(1, "farsight1off", 3968.0 + 37.0, -3968.0 + 45.0, 1)
    call Probe_Seer(2, "farsight2", -3968.0, 3968.0, 2)
    set probe_kind[3] = "flare"
    set probe_x[3] = 3968.0
    set probe_y[3] = 3968.0
    if not UnitUseItemPoint(u, UnitAddItemById(u, 'fgun'), 3968.0, 3968.0) then
        call Preload("PROBE c3 flare refused")
    endif
    call TimerStart(CreateTimer(), 2.5, false, function Probe_Arm)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(0.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Cast)
endfunction
