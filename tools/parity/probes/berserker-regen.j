//===========================================================================
// PROBE: life regeneration of Headhunters turned into Berserkers with Troll Regeneration (issue #1891). Player 0 has
// Troll Regeneration (Rotr); player 2 has none. Each has a Headhunter made before Berserker Upgrade (Robk) and a
// Berserker made after it; Robk is researched at 0.2 s, which turns the Headhunters into Berserkers. Every unit's
// life is set to 100 at 1.0 s and logged with its type every 1 s to 21 s. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/berserker-regen.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array br_u
//     string array br_name
//     integer br_n = 0
//     integer br_tick = 0
// endglobals
//===========================================================================
function BR_Add takes string name, integer p, integer ut returns nothing
    local integer i = br_n
    set br_u[i] = CreateUnit(Player(p), ut, -3000.0 + I2R(i) * 700.0, -2000.0, 0.0)
    call SetUnitAcquireRange(br_u[i], 0.0)
    set br_name[i] = name
    set br_n = br_n + 1
endfunction

function BR_Log takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= br_n
        call Preload("PROBE " + br_name[i] + " t=" + I2S(br_tick) + " " + UnitId2String(GetUnitTypeId(br_u[i])) + " life=" + R2SW(GetUnitState(br_u[i], UNIT_STATE_LIFE), 1, 2) + "/" + I2S(BlzGetUnitMaxHP(br_u[i])))
        set i = i + 1
    endloop
endfunction

function BR_Tick takes nothing returns nothing
    local integer i = 0
    set br_tick = br_tick + 1
    if br_tick == 2 then
        call SetPlayerTechResearched(Player(0), 'Robk', 1)
        call SetPlayerTechResearched(Player(2), 'Robk', 1)
        call BR_Add("bers-made-rotr", 0, 'otbk')
        call BR_Add("bers-made", 2, 'otbk')
    elseif br_tick == 10 then
        loop
            exitwhen i >= br_n
            call SetUnitState(br_u[i], UNIT_STATE_LIFE, 100.0)
            set i = i + 1
        endloop
    endif
    if br_tick >= 10 and ModuloInteger(br_tick, 10) == 0 then
        call BR_Log()
    endif
    if br_tick == 210 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("berserker-regen.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function BR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function BR_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rotr', 1)
    call BR_Add("hunter-rotr", 0, 'ohun')
    call BR_Add("hunter", 2, 'ohun')
    call TimerStart(CreateTimer(), 0.1, true, function BR_Tick)
endfunction
