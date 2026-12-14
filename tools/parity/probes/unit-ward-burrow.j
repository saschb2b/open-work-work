//===========================================================================
// PROBE: does a Sentry Ward reveal burrowed Crypt Fiends (#1813)? Night (time 0, frozen); player 1 sees the map
// through a fog modifier and has Rowd 2. W: player 1's Witch Doctor at (-2500, 1000), full mana, ordered evileye at
// (-2500, 1100) at 1.0 s; burrowed Fiends of player 0 east of that point at 300, 600, 850 and 1000, and player 0's
// Shades (permanently invisible) north of it at the same distances. S: a Shade of player 1 at (1500, -1500) with
// burrowed Fiends of player 0 300 and 600 east of it. W2: a second Witch Doctor of player 1 at (1500, 1500) left at
// its starting mana, as in unit-stealth-cargo.j, ordered evileye 100 north of itself at 1.0 s. Logged: the evileye order's result and the Witch Doctor's mana
// before and after; every second each oeye of player 1 with its position and life; every 0.1 s each change of
// IsUnitInvisible, IsUnitVisible and IsUnitDetected for player 1, and of the Fiend's burrowed form (its type id).
// `python3 tools/oww.py parity tools/parity/probes/unit-ward-burrow.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array wb_u
//     string array wb_name
//     integer array wb_last
//     integer wb_n = 0
//     integer wb_tick = 0
//     unit wb_wd = null
//     unit wb_wd2 = null
// endglobals
//===========================================================================
function WB_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(wb_tick) + " " + s)
endfunction

function WB_Watch takes string name, integer id, real x, real y, boolean burrow returns nothing
    set wb_u[wb_n] = CreateUnit(Player(0), id, x, y, 0.0)
    call SetUnitAcquireRange(wb_u[wb_n], 0.0)
    if burrow then
        call IssueImmediateOrder(wb_u[wb_n], "burrow")
    endif
    set wb_name[wb_n] = name
    set wb_last[wb_n] = -1
    set wb_n = wb_n + 1
endfunction

function WB_State takes unit u returns integer
    local integer s = 0
    if IsUnitInvisible(u, Player(1)) then
        set s = s + 1
    endif
    if IsUnitVisible(u, Player(1)) then
        set s = s + 2
    endif
    if IsUnitDetected(u, Player(1)) then
        set s = s + 4
    endif
    if GetUnitTypeId(u) == 'ucrm' then
        set s = s + 8
    endif
    return s
endfunction

function WB_Ward takes nothing returns nothing
    local unit u = GetEnumUnit()
    call WB_Log("ward x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))) + " life=" + I2S(R2I(GetWidgetLife(u))))
    set u = null
endfunction

function WB_IsWard takes nothing returns boolean
    return GetUnitTypeId(GetFilterUnit()) == 'oeye'
endfunction

function WB_Tick takes nothing returns nothing
    local integer i = 0
    local integer s
    local group g
    set wb_tick = wb_tick + 1
    if wb_tick == 10 then
        call WB_Log("wd mana=" + I2S(R2I(GetUnitState(wb_wd, UNIT_STATE_MANA))) + " wd2 mana=" + I2S(R2I(GetUnitState(wb_wd2, UNIT_STATE_MANA))) + " max=" + I2S(R2I(GetUnitState(wb_wd2, UNIT_STATE_MAX_MANA))))
        if IssuePointOrder(wb_wd, "evileye", -2500.0, 1100.0) then
            call WB_Log("evileye ok")
        else
            call WB_Log("evileye refused")
        endif
        if IssuePointOrder(wb_wd2, "evileye", GetUnitX(wb_wd2), GetUnitY(wb_wd2) + 100.0) then
            call WB_Log("wd2 evileye ok")
        else
            call WB_Log("wd2 evileye refused")
        endif
    elseif wb_tick == 20 then
        call WB_Log("wd mana=" + I2S(R2I(GetUnitState(wb_wd, UNIT_STATE_MANA))) + " wd2 mana=" + I2S(R2I(GetUnitState(wb_wd2, UNIT_STATE_MANA))))
    endif
    if wb_tick - (wb_tick / 10) * 10 == 0 then
        set g = CreateGroup()
        call GroupEnumUnitsOfPlayer(g, Player(1), Condition(function WB_IsWard))
        call ForGroup(g, function WB_Ward)
        call DestroyGroup(g)
        set g = null
    endif
    loop
        exitwhen i >= wb_n
        set s = WB_State(wb_u[i])
        if s != wb_last[i] then
            call WB_Log(wb_name[i] + " invis=" + I2S(ModuloInteger(s, 2)) + " vis=" + I2S(ModuloInteger(s / 2, 2)) + " det=" + I2S(ModuloInteger(s / 4, 2)) + " burrowed=" + I2S(s / 8))
            set wb_last[i] = s
        endif
        set i = i + 1
    endloop
    if wb_tick >= 200 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-ward-burrow.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function WB_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function WB_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call SetTimeOfDayScale(0.0)
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, Rect(-8000.0, -8000.0, 8000.0, 8000.0), true, false))
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(1), 'Rowd', 2)
    set wb_wd = CreateUnit(Player(1), 'odoc', -2500.0, 1000.0, 0.0)
    call SetUnitAcquireRange(wb_wd, 0.0)
    call SetUnitState(wb_wd, UNIT_STATE_MANA, GetUnitState(wb_wd, UNIT_STATE_MAX_MANA))
    call WB_Watch("wf300", 'ucry', -2500.0 + 300.0, 1100.0, true)
    call WB_Watch("wf600", 'ucry', -2500.0 + 600.0, 1100.0, true)
    call WB_Watch("wf850", 'ucry', -2500.0 + 850.0, 1100.0, true)
    call WB_Watch("wf1000", 'ucry', -2500.0 + 1000.0, 1100.0, true)
    call WB_Watch("ws300", 'ushd', -2500.0, 1100.0 + 300.0, false)
    call WB_Watch("ws600", 'ushd', -2500.0, 1100.0 + 600.0, false)
    call WB_Watch("ws850", 'ushd', -2500.0, 1100.0 + 850.0, false)
    call WB_Watch("ws1000", 'ushd', -2500.0, 1100.0 + 1000.0, false)
    set wb_wd2 = CreateUnit(Player(1), 'odoc', 1500.0, 1500.0, 0.0)
    call SetUnitAcquireRange(wb_wd2, 0.0)
    set u = CreateUnit(Player(1), 'ushd', 1500.0, -1500.0, 0.0)
    call WB_Watch("sf300", 'ucry', 1500.0 + 300.0, -1500.0, true)
    call WB_Watch("sf600", 'ucry', 1500.0 + 600.0, -1500.0, true)
    call TimerStart(CreateTimer(), 0.1, true, function WB_Tick)
    set u = null
endfunction
