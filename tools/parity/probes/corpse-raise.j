// PROBE (issue #3074): who raises a corpse of CreateCorpse in 1.29.2, and which corpses tell of their decay. Play it
// with the decay constants of create-corpse-misc.txt (flesh 4, bones 10 s).
//   decay, summon   the events of every player's units, with the time since the start and the owner
//   gone            when a corpse's handle was removed (polled every 0.1 s)
//   corpse          at 17 s: each dead unit there, its type and owner, and whether it is hidden
// Far apart, at 0 s: a Necromancer with autocast on beside a Knight's corpse of CreateCorpse; one beside a corpse
// whose decay is suspended; a Graveyard; a Meat Wagon with Exhume Corpses; a Demolisher and a Knight killed.
// Run: tools/oww.py parity corpse-raise --ensure --timeout 120 --import war3mapMisc.txt=tools/parity/probes/create-corpse-misc.txt
// globals
//     unit array crs_unit
//     string array crs_name
//     integer crs_n = 0
//     timer crs_clock = null
// endglobals

function CRS_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(crs_clock), 1, 1) + " " + s)
endfunction

function CRS_Who takes unit u returns string
    return UnitId2String(GetUnitTypeId(u)) + " p" + I2S(GetPlayerId(GetOwningPlayer(u)))
endfunction

function CRS_Add takes unit u, string name returns unit
    set crs_unit[crs_n] = u
    set crs_name[crs_n] = name
    set crs_n = crs_n + 1
    return u
endfunction

function CRS_Decay takes nothing returns nothing
    call CRS_Log("decay " + CRS_Who(GetTriggerUnit()))
endfunction

function CRS_Summon takes nothing returns nothing
    call CRS_Log("summon " + CRS_Who(GetSummonedUnit()))
    call RemoveUnit(GetSummonedUnit())
endfunction

function CRS_Event takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    loop
        exitwhen i > PLAYER_NEUTRAL_PASSIVE
        call TriggerRegisterPlayerUnitEvent(t, Player(i), e, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, c)
endfunction

function CRS_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= crs_n
        if crs_unit[i] != null and GetUnitTypeId(crs_unit[i]) == 0 then
            call CRS_Log("gone " + crs_name[i])
            set crs_unit[i] = null
        endif
        set i = i + 1
    endloop
endfunction

function CRS_Left takes nothing returns nothing
    local unit u = GetEnumUnit()
    local string s = "grave"
    if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 and GetUnitTypeId(u) != 'hkni' then
        if GetUnitX(u) > -3400.0 then
            set s = "wagon"
        endif
        if IsUnitHidden(u) then
            call CRS_Log("corpse " + s + " " + CRS_Who(u) + " hidden")
        else
            call CRS_Log("corpse " + s + " " + CRS_Who(u))
        endif
        call CRS_Add(u, s)
    endif
    set u = null
endfunction

function CRS_At17 takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function CRS_Left)
    call DestroyGroup(g)
endfunction

function CRS_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("corpse-raise.txt")
endfunction

function CRS_Necro takes real x, real y returns nothing
    local unit u = CreateUnit(Player(0), 'unec', x, y, 270.0)
    call SetUnitState(u, UNIT_STATE_MANA, 200.0)
    call IssueImmediateOrder(u, "raisedeadon")
endfunction

function CRS_Begin takes nothing returns nothing
    call TimerStart(crs_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function CRS_Poll)
    call CRS_Necro(-4400.0, -2500.0)
    call CRS_Add(CreateCorpse(Player(0), 'hkni', -4300.0, -2500.0, 270.0), "fresh")
    call CRS_Necro(-2800.0, -2500.0)
    call UnitSuspendDecay(CRS_Add(CreateCorpse(Player(0), 'hkni', -2700.0, -2500.0, 270.0), "suspended"), true)
    call CreateUnit(Player(0), 'ugrv', -4200.0, -4300.0, 270.0)
    call SetPlayerTechResearched(Player(0), 'Ruex', 1)
    call CreateUnit(Player(0), 'umtw', -2700.0, -4300.0, 270.0)
    call KillUnit(CRS_Add(CreateUnit(Player(0), 'ocat', 5000.0, 0.0, 270.0), "demolisher"))
    call KillUnit(CRS_Add(CreateUnit(Player(0), 'hkni', 5000.0, -500.0, 270.0), "knight"))
    call TimerStart(CreateTimer(), 17.0, false, function CRS_At17)
    call TimerStart(CreateTimer(), 35.0, false, function CRS_End)
endfunction

function CRS_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    set crs_clock = CreateTimer()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function CRS_RemoveOne)
    call DestroyGroup(g)
    call CRS_Event(EVENT_PLAYER_UNIT_DECAY, function CRS_Decay)
    call CRS_Event(EVENT_PLAYER_UNIT_SUMMON, function CRS_Summon)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
    call TimerStart(CreateTimer(), 1.0, false, function CRS_Begin)
endfunction
