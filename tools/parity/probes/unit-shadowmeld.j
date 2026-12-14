//===========================================================================
// PROBE: when Shadowmeld hides an Archer (#1688). Time of day starts at 17.9 and runs (night at 18.0); player 1 sees
// the map through a fog modifier. Archers of player 0, acquisition 0, far apart: A, C, D and E made at map start in
// daylight, and F; N42 to N74 made every 0.4 s from 2.1 s to 3.7 s (around nightfall); B made at 4.0 s at night.
// Indices: A 0, C 1, D 2, E 3, F 4. At 5.0 s C walks 300 east and F is ordered to Hide (ambush); at 7.0 s D and F
// are ordered to stop and E to hold position. Logged every 0.05 s: each change of IsUnitInvisible(archer, Player(1)), the time of day each 0.25 s
// until 5 s, and C's x each tick while it moves.
// `python3 tools/oww.py parity tools/parity/probes/unit-shadowmeld.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array sm_u
//     string array sm_name
//     integer array sm_last
//     integer sm_n = 0
//     integer sm_tick = 0
//     integer sm_cx = 0
// endglobals
//===========================================================================
function SM_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(sm_tick) + " " + s)
endfunction

function B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function SM_Add takes string name, real x, real y returns nothing
    set sm_u[sm_n] = CreateUnit(Player(0), 'earc', x, y, 0.0)
    call SetUnitAcquireRange(sm_u[sm_n], 0.0)
    set sm_name[sm_n] = name
    set sm_last[sm_n] = -1
    set sm_n = sm_n + 1
endfunction

function SM_Tick takes nothing returns nothing
    local integer i = 0
    local integer s
    set sm_tick = sm_tick + 1
    if sm_tick >= 42 and sm_tick <= 74 and sm_tick - ((sm_tick - 42) / 8) * 8 == 42 then
        call SM_Add("N" + I2S(sm_tick), -3000.0 + I2R(sm_tick - 42) * 50.0, 2400.0)
    endif
    if sm_tick == 80 then
        call SM_Add("B", -1400.0, 1400.0)
    elseif sm_tick == 100 then
        call IssuePointOrder(sm_u[1], "move", GetUnitX(sm_u[1]) + 300.0, GetUnitY(sm_u[1]))
        call SM_Log("F ambush=" + B2S(IssueImmediateOrder(sm_u[4], "ambush")))
    elseif sm_tick == 140 then
        call IssueImmediateOrder(sm_u[2], "stop")
        call IssueImmediateOrder(sm_u[3], "holdposition")
        call IssueImmediateOrder(sm_u[4], "stop")
    endif
    if sm_tick <= 100 and sm_tick - (sm_tick / 5) * 5 == 0 then
        call SM_Log("tod=" + R2SW(GetFloatGameState(GAME_STATE_TIME_OF_DAY), 1, 3))
    endif
    if R2I(GetUnitX(sm_u[1])) != sm_cx then
        set sm_cx = R2I(GetUnitX(sm_u[1]))
        call SM_Log("C x=" + I2S(sm_cx))
    endif
    loop
        exitwhen i >= sm_n
        set s = 0
        if IsUnitInvisible(sm_u[i], Player(1)) then
            set s = 1
        endif
        if s != sm_last[i] then
            call SM_Log(sm_name[i] + " invis=" + I2S(s))
            set sm_last[i] = s
        endif
        set i = i + 1
    endloop
    if sm_tick >= 260 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-shadowmeld.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function SM_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function SM_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 17.9)
    call SetTimeOfDayScale(1.0)
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, Rect(-8000.0, -8000.0, 8000.0, 8000.0), true, false))
    call SM_Add("A", -2600.0, -2000.0)
    call SM_Add("C", -1400.0, -2000.0)
    call SM_Add("D", -2600.0, 0.0)
    call SM_Add("E", -1400.0, 0.0)
    call SM_Add("F", -2000.0, 1000.0)
    set sm_cx = R2I(GetUnitX(sm_u[1]))
    call TimerStart(CreateTimer(), 0.05, true, function SM_Tick)
endfunction
