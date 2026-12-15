// Sample both enemy visibility queries across the order and the change of form (#1820).
// globals
//     unit fu_unit
//     integer fu_tick = 0
// endglobals

function FU_Sample takes nothing returns nothing
    local integer invis = 0
    local integer vis = 0
    if IsUnitInvisible(fu_unit, Player(1)) then
        set invis = 1
    endif
    if IsUnitVisible(fu_unit, Player(1)) then
        set vis = 1
    endif
    call Preload("PROBE t=" + I2S(fu_tick) + " id=" + I2S(GetUnitTypeId(fu_unit)) + " invis=" + I2S(invis) + " vis=" + I2S(vis))
endfunction

function FU_Tick takes nothing returns nothing
    set fu_tick = fu_tick + 1
    if fu_tick == 10 then
        call IssueImmediateOrder(fu_unit, "burrow")
    elseif fu_tick == 100 then
        call FU_Sample()
        if not IssueImmediateOrder(fu_unit, "unburrow") then
            call Preload("PROBE refused")
        endif
    endif
    if fu_tick >= 100 then
        call FU_Sample()
    endif
    if fu_tick == 130 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("fiend-unburrow.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    set fu_unit = CreateUnit(Player(0), 'ucry', 0.0, -2600.0, 0.0)
    call SetUnitAcquireRange(fu_unit, 0.0)
    call TimerStart(CreateTimer(), 0.1, true, function FU_Tick)
endfunction
