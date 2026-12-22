// SCENE for input-probe.py (#3298): the info panel of a holder with units aboard. Chat line sN; the script takes the
// pictures.
// Rows: in and the names of the units aboard, once the stage stands and whenever that changes.
// The holds have their stock sizes, or others in a map of maptool's (docs/games/warcraft-3/hold-panel.md).
//   s1  an Orc Burrow with one Peon
//   s2  the same with four, of full, 60 %, 25 % and full life
//   s3  a Goblin Zeppelin with a Footman, two Siege Engines (cargoSize 4) and a Footman of 60 % life
//   s4  the same with eight Footmen
//   s5  an Entangled Gold Mine with two Wisps, the first of 60 % life
//   s6  a Meat Wagon with three Footman corpses
//   s7  a Human Transport Ship with six Footmen
//   s8  an enemy's Goblin Zeppelin with two Footmen
//   s9  an ally's, without shared control
//   s10 an ally's, with shared control
//   s11 an Entangled Gold Mine without a Wisp
// globals
//     string hp_state = ""
//     unit hp_a = null
//     unit array hp_u
//     integer hp_n = 0
//     player hp_owner = null
//     real hp_x = 0.0
//     real hp_y = 0.0
// endglobals

function HP_Add takes unit u, string name returns unit
    set ip_made[ip_mades] = IP_Tag(u, name)
    set ip_mades = ip_mades + 1
    return u
endfunction

function HP_Unit takes integer id, real dx, real dy, real life returns nothing
    set hp_u[hp_n] = HP_Add(CreateUnit(hp_owner, id, hp_x + dx, hp_y + dy, 0.0), "u" + I2S(hp_n))
    call SetWidgetLife(hp_u[hp_n], GetUnitState(hp_u[hp_n], UNIT_STATE_MAX_LIFE) * life)
    set hp_n = hp_n + 1
endfunction

// Each walks aboard after the one before it, so the seats are in the order they were made.
function HP_Board takes real apart returns nothing
    local integer i = 0
    loop
        exitwhen i == hp_n
        call IssueTargetOrder(hp_u[i], "smart", hp_a)
        call TriggerSleepAction(apart)
        set i = i + 1
    endloop
endfunction

function HP_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set hp_a = HP_Add(GetEnumUnit(), "holder")
    endif
endfunction

function HP_Mine takes boolean wisps returns nothing
    local unit m = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', hp_x, hp_y, 270.0)
    local group g = CreateGroup()
    call SetResourceAmount(m, 5000)
    call IssueTargetOrder(HP_Add(CreateUnit(Player(0), 'etol', hp_x, hp_y + 640.0, 270.0), "tree"), "entangleinstant", m)
    call HP_Unit('ewsp', 400.0, 0.0, 0.6)
    call HP_Unit('ewsp', 400.0, 100.0, 1.0)
    call TriggerSleepAction(6.0)
    call GroupEnumUnitsInRange(g, hp_x, hp_y, 1000.0, null)
    call ForGroup(g, function HP_FindMine)
    call DestroyGroup(g)
    if wisps then
        call IssueTargetOrder(hp_u[0], "harvest", hp_a)
        call TriggerSleepAction(2.0)
        call IssueTargetOrder(hp_u[1], "harvest", hp_a)
        call TriggerSleepAction(2.0)
    endif
    set g = null
    set m = null
endfunction

function HP_Corpses takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 3
        set hp_u[i] = HP_Add(CreateCorpse(Player(0), 'hfoo', hp_x + 150.0, hp_y - 100.0 + 100.0 * i, 0.0), "u" + I2S(i))
        set i = i + 1
    endloop
    set hp_n = 3
    set i = 0
    loop
        exitwhen i == 3
        call IssueTargetOrder(hp_a, "loadcorpse", hp_u[i])
        call TriggerSleepAction(2.5)
        set i = i + 1
    endloop
endfunction

function HP_Footmen takes integer n returns nothing
    local integer i = 0
    loop
        exitwhen i == n
        call HP_Unit('hfoo', 130.0 + 70.0 * (i / 4), -105.0 + 70.0 * ModuloInteger(i, 4), 1.0)
        set i = i + 1
    endloop
endfunction

function HP_Holder takes integer id returns nothing
    set hp_a = HP_Add(CreateUnit(hp_owner, id, hp_x, hp_y, 0.0), "holder")
endfunction

function HP_Look takes nothing returns nothing
    local string s = "in"
    local integer i = 0
    if ip_keep or hp_a == null then
        return
    endif
    loop
        exitwhen i == hp_n
        if IsUnitInTransport(hp_u[i], hp_a) or IsUnitLoaded(hp_u[i]) then
            set s = s + " u" + I2S(i)
        endif
        set i = i + 1
    endloop
    if s != hp_state then
        set hp_state = s
        call IP_Row(s)
    endif
endfunction

function HP_Ready takes nothing returns nothing
    call ClearSelection()
    call SelectUnit(hp_a, true)
    set hp_state = ""
    set ip_keep = false
    call HP_Look()
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    set ip_keep = true
    call IP_Clean()
    loop
        exitwhen hp_n == 0
        set hp_n = hp_n - 1
        call RemoveUnit(hp_u[hp_n])
    endloop
    set hp_owner = Player(0)
    if n >= 8 and n <= 10 then
        set hp_owner = Player(1)
    endif
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, n == 9 or n == 10)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, n == 9 or n == 10)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_CONTROL, n == 10)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_ADVANCED_CONTROL, n == 10)
    if n <= 2 then
        call HP_Holder('otrb')
        call HP_Unit('opeo', 220.0, 0.0, 1.0)
        if n == 2 then
            call HP_Unit('opeo', 220.0, 80.0, 0.6)
            call HP_Unit('opeo', 220.0, -80.0, 0.25)
            call HP_Unit('opeo', 220.0, 160.0, 1.0)
        endif
        call HP_Board(1.0)
    elseif n == 3 then
        call HP_Holder('nzep')
        call HP_Unit('hfoo', 100.0, 0.0, 1.0)
        call HP_Unit('hmtt', 0.0, 180.0, 1.0)
        call HP_Unit('hmtt', 0.0, -180.0, 1.0)
        call HP_Unit('hfoo', -130.0, 0.0, 0.6)
        call HP_Board(1.5)
    elseif n == 4 then
        call HP_Holder('nzep')
        call HP_Footmen(8)
        call HP_Board(0.7)
    elseif n == 5 or n == 11 then
        call HP_Mine(n == 5)
    elseif n == 6 then
        call HP_Holder('umtw')
        call HP_Corpses()
    elseif n == 7 then
        call HP_Holder('hbot')
        call HP_Footmen(6)
        call HP_Board(0.7)
    else
        call HP_Holder('nzep')
        call HP_Footmen(2)
        call HP_Board(0.7)
    endif
    call HP_Ready()
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set hp_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set hp_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(hp_x, hp_y)
    call TimerStart(CreateTimer(), 0.05, true, function HP_Look)
    call IP_Begin(150.0)
endfunction
