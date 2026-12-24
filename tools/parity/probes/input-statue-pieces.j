// SCENE for input-probe.py (#3333): how long the pieces of a statue stay that turns into a Destroyer, by the clock.
//   s1 one statue ordered into the form at once; the figures are the seconds since the order
//   s2 three Footmen killed at once: corpses and what they spawn
// globals
//     unit array pc_u
//     texttag pc_tag = null
//     timer pc_clock = null
// endglobals

function PC_Tick takes nothing returns nothing
    call SetTextTagText(pc_tag, I2S(ip_stage) + "  " + R2SW(TimerGetElapsed(pc_clock), 1, 2), 0.06)
endfunction

function PC_Clear takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000.0, 0.0)
    call SetCameraPosition(0.0, -400.0)
    if ip_stage == 1 then
        set pc_u[0] = IP_Make(Player(0), 'uobs', 0.0, -300.0, "a")
        call TimerStart(pc_clock, 100.0, false, null)
        call IssueImmediateOrder(pc_u[0], "avengerform")
    elseif ip_stage == 2 then
        set pc_u[0] = IP_Make(Player(0), 'nglm', -300.0, -300.0, "b")
        set pc_u[1] = IP_Make(Player(0), 'ngsp', 0.0, -300.0, "c")
        set pc_u[2] = IP_Make(Player(0), 'uobs', 300.0, -300.0, "d")
        call TimerStart(pc_clock, 100.0, false, null)
        call KillUnit(pc_u[0])
        call KillUnit(pc_u[1])
        call KillUnit(pc_u[2])
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set pc_clock = CreateTimer()
    call EnumDestructablesInRect(Rect(-2500.0, -3500.0, 2500.0, 2500.0), null, function PC_Clear)
    call FogMaskEnable(false)
    call FogEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetPlayerTechResearched(Player(0), 'Rusp', 1)
    set pc_tag = CreateTextTag()
    call SetTextTagPos(pc_tag, -400.0, -700.0, 0.0)
    call SetTextTagVisibility(pc_tag, true)
    call TimerStart(CreateTimer(), 0.02, true, function PC_Tick)
    call SetCameraPosition(0.0, -400.0)
    call IP_Begin(60.0)
endfunction
