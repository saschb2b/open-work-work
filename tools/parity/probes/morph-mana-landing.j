//===========================================================================
// PROBE: what a morph does to current mana when it lands (issue #1890). Druids of the Claw (Bear Form) and Spirit
// Walkers (Ethereal Form) of player 0, with both trainings at their top level, and of player 2, with only Bear Form's
// requirement (Druid of the Claw Adept Training, Redc 1). Each is
// ordered into its form at 0.2 s and its mana set to 0, 50 or 150 at 0.3 s; it is ordered back at 3.0 s and its mana
// set to the same value at 3.1 s. Mana (to 0.01) and max mana are logged every 0.1 s from 0.3 s to 2.5 s and from
// 3.1 s to 5.5 s, with the unit's type. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/morph-mana-landing.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array mml_u
//     string array mml_name
//     string array mml_on
//     string array mml_off
//     real array mml_mana
//     integer mml_n = 0
//     integer mml_tick = 0
// endglobals
//===========================================================================
function MML_Add takes string name, integer p, integer ut, string on, string off, real mana returns nothing
    local integer i = mml_n
    set mml_u[i] = CreateUnit(Player(p), ut, -3000.0 + I2R(ModuloInteger(i, 6)) * 700.0, -2000.0 + I2R(i / 6) * 700.0, 0.0)
    call SetUnitAcquireRange(mml_u[i], 0.0)
    set mml_name[i] = name
    set mml_on[i] = on
    set mml_off[i] = off
    set mml_mana[i] = mana
    set mml_n = mml_n + 1
endfunction

function MML_Log takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= mml_n
        call Preload("PROBE " + mml_name[i] + " t=" + I2S(mml_tick) + " " + GetObjectName(GetUnitTypeId(mml_u[i])) + " " + UnitId2String(GetUnitTypeId(mml_u[i])) + " mana=" + R2SW(GetUnitState(mml_u[i], UNIT_STATE_MANA), 1, 2) + "/" + I2S(BlzGetUnitMaxMana(mml_u[i])))
        set i = i + 1
    endloop
endfunction

function MML_Each takes integer what returns nothing
    local integer i = 0
    loop
        exitwhen i >= mml_n
        if what == 0 then
            call IssueImmediateOrder(mml_u[i], mml_on[i])
        elseif what == 1 then
            call IssueImmediateOrder(mml_u[i], mml_off[i])
        else
            call SetUnitState(mml_u[i], UNIT_STATE_MANA, mml_mana[i])
        endif
        set i = i + 1
    endloop
endfunction

function MML_Tick takes nothing returns nothing
    set mml_tick = mml_tick + 1
    if mml_tick == 2 then
        call MML_Each(0)
    elseif mml_tick == 3 or mml_tick == 31 then
        call MML_Each(2)
    elseif mml_tick == 30 then
        call MML_Each(1)
    endif
    if (mml_tick >= 3 and mml_tick <= 25) or (mml_tick >= 31 and mml_tick <= 55) then
        call MML_Log()
    endif
    if mml_tick == 56 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("morph-mana-landing.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MML_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MML_Pair takes string name, integer ut, string on, string off returns nothing
    call MML_Add(name + "-up-0", 0, ut, on, off, 0.0)
    call MML_Add(name + "-up-50", 0, ut, on, off, 50.0)
    call MML_Add(name + "-up-150", 0, ut, on, off, 150.0)
    call MML_Add(name + "-0", 2, ut, on, off, 0.0)
    call MML_Add(name + "-50", 2, ut, on, off, 50.0)
    call MML_Add(name + "-150", 2, ut, on, off, 150.0)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function MML_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(2), 'Redc', 1)
    call MML_Pair("claw", 'edoc', "bearform", "unbearform")
    call MML_Pair("spw", 'ospw', "uncorporealform", "corporealform")
    call TimerStart(CreateTimer(), 0.1, true, function MML_Tick)
endfunction
