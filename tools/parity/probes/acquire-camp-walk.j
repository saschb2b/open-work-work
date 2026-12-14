//===========================================================================
// PROBE (#1338, #1340's Golem): how soon a camp creep the map placed acquires an enemy that walks into its range. The
// camp of shore-attack.j on Lost Temple (the creeps within 500 of (1600, -7072), a Rock Golem among them). Every 5.137 s
// a Peasant of player 0 (100000 life) is made 700 north of the camp centre and walks to it. A 0.01 s watch logs the
// first moment it is within a creep's acquisition range (`in`, the creep's type and distance); each creep's
// EVENT_UNIT_ACQUIRED_TARGET logs the acquisition (`acq`), and the Peasant is removed so the camp walks home before the
// next round. 12 rounds (62 s). The step is no multiple of 0.5 s, so the walker enters at every point of a 0.5 s cycle.
// `python3 tools/oww.py parity tools/parity/probes/acquire-camp-walk.j --record` splices it into (4)LostTemple.w3m.
// The results are in docs/games/warcraft-3/neutral-creep-guard.md#walking-into-range.
//
// globals
//     unit probe_p = null
//     boolean probe_in = false
//     group probe_camp = null
//     integer probe_k = 0
//     timer probe_clock = CreateTimer()
// endglobals
//===========================================================================
function Probe_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(probe_clock), 1, 3) + " " + s)
endfunction

function Probe_Dist takes unit u returns real
    local real dx = GetUnitX(probe_p) - GetUnitX(u)
    local real dy = GetUnitY(probe_p) - GetUnitY(u)
    return SquareRoot(dx * dx + dy * dy)
endfunction

function Probe_Acquired takes nothing returns nothing
    local unit u = GetTriggerUnit()
    if probe_p != null and GetEventTargetUnit() == probe_p then
        call Probe_Log("acq " + I2S(GetUnitTypeId(u)) + " d=" + R2SW(Probe_Dist(u), 1, 1))
        call RemoveUnit(probe_p)
        set probe_p = null
    endif
    set u = null
endfunction

function Probe_Check takes nothing returns nothing
    local unit u = GetEnumUnit()
    if probe_p != null and not probe_in and Probe_Dist(u) <= GetUnitAcquireRange(u) then
        set probe_in = true
        call Probe_Log("in " + I2S(GetUnitTypeId(u)) + " d=" + R2SW(Probe_Dist(u), 1, 1))
    endif
    set u = null
endfunction

function Probe_Watch takes nothing returns nothing
    call ForGroup(probe_camp, function Probe_Check)
endfunction

function Probe_Round takes nothing returns nothing
    set probe_k = probe_k + 1
    if probe_k > 12 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("acquire-camp-walk.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call Probe_Log("round " + I2S(probe_k))
    if probe_p != null then
        call Probe_Log("miss")
        call RemoveUnit(probe_p)
    endif
    set probe_p = CreateUnit(Player(0), 'hpea', 1600, -6372, 270)
    set probe_in = false
    call BlzSetUnitMaxHP(probe_p, 100000)
    call SetWidgetLife(probe_p, 100000)
    call IssuePointOrder(probe_p, "move", 1600, -7072)
endfunction

function Probe_Camp takes nothing returns nothing
    local unit u = GetEnumUnit()
    call Probe_Log("creep " + I2S(GetUnitTypeId(u)) + " " + I2S(R2I(GetUnitX(u))) + "," + I2S(R2I(GetUnitY(u))) + " acq=" + R2SW(GetUnitAcquireRange(u), 1, 0))
    set u = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(probe_clock, 100000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    set probe_camp = CreateGroup()
    call GroupEnumUnitsInRange(g, 1600., -7072., 500., null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call GroupAddUnit(probe_camp, u)
            call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ACQUIRED_TARGET)
        endif
    endloop
    call DestroyGroup(g)
    call ForGroup(probe_camp, function Probe_Camp)
    call TriggerAddAction(t, function Probe_Acquired)
    call TimerStart(CreateTimer(), 0.01, true, function Probe_Watch)
    call TimerStart(CreateTimer(), 5.137, true, function Probe_Round)
endfunction
