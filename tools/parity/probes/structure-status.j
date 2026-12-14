// Does a structure's info panel show a "Status:" line (#1879)? Player 0's Town Hall on Lost Temple is selected from
// 1 s; at 2 s a Druid of the Talon of Player(1), an enemy, casts Faerie Fire on it. Shoot the panel before (no buff)
// and after (Faerie Fire). Rows "PROBE t=<s> buff=<FF on the hall 0/1>" each second.
// Build the map with tools/oww_parity.py's prepare() and run
// `tools/oww.py retail MAP --do "wait 30; key Space; wait 5; key Space; wait 2; shot a; ...; shot l"`.
// globals
//     unit sst_hall = null
//     unit sst_druid = null
//     integer sst_t = 0
// endglobals

function Sst_Tick takes nothing returns nothing
    local group g
    set sst_t = sst_t + 1
    if sst_t == 1 then
        // The melee starting units come from a trigger after main, so the hall is found here.
        set g = CreateGroup()
        call GroupEnumUnitsOfPlayer(g, Player(0), null)
        loop
            set sst_hall = FirstOfGroup(g)
            exitwhen sst_hall == null or GetUnitTypeId(sst_hall) == 'htow'
            call GroupRemoveUnit(g, sst_hall)
        endloop
        call DestroyGroup(g)
        set sst_druid = CreateUnit(Player(1), 'edot', GetUnitX(sst_hall) + 400.0, GetUnitY(sst_hall), 180.0)
        call SetUnitState(sst_druid, UNIT_STATE_MANA, 500.0)
        call SetUnitAcquireRange(sst_druid, 0.0)
        call ClearSelection()
        call SelectUnit(sst_hall, true)
        call PanCameraToTimed(GetUnitX(sst_hall), GetUnitY(sst_hall), 0.0)
    elseif sst_t == 2 then
        call IssueTargetOrder(sst_druid, "faeriefire", sst_hall)
    endif
    call Preload("PROBE t=" + I2S(sst_t) + " buff=" + I2S(IntegerTertiaryOp(UnitHasBuffBJ(sst_hall, 'Bfae'), 1, 0)))
    if sst_t == 20 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("structure-status.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 1.0, true, function Sst_Tick)
endfunction
