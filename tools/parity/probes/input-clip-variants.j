// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3228, #2977): which of a clip's variants a unit
// plays. A Footman has "Stand - 1", "Stand - 2" and "Stand - 4" of rarity 0, 4 and 5, and two attacks of rarity 0.
//   row 1  eight Footmen left alone
//   row 2  eight given "stand" with RARITY_RARE
//   row 3  eight given "stand" with RARITY_FREQUENT
//   row 4  eight that strike a Farm each
// globals
//     unit array cv_unit
//     texttag cv_tag = null
//     timer cv_clock = null
// endglobals

function CV_Tick takes nothing returns nothing
    call SetTextTagText(cv_tag, R2SW(TimerGetElapsed(cv_clock), 1, 2), 0.06)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    if ip_stage == 1 then
        loop
            exitwhen i == 8
            call SetUnitAnimationWithRarity(cv_unit[8 + i], "stand", RARITY_RARE)
            call SetUnitAnimationWithRarity(cv_unit[16 + i], "stand", RARITY_FREQUENT)
            call IssueTargetOrder(cv_unit[24 + i], "attack", cv_unit[32 + i])
            set i = i + 1
        endloop
        call TimerStart(cv_clock, 100.0, false, null)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local real x
    local real y
    call IP_Clean()
    set cv_clock = CreateTimer()
    call FogMaskEnable(false)
    call FogEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    loop
        exitwhen i == 40
        set x = -455.0 + 130.0 * I2R(i - (i / 8) * 8)
        set y = 300.0 - 170.0 * I2R(i / 8)
        if i < 32 then
            set cv_unit[i] = CreateUnit(Player(0), 'hfoo', x, y, 270.0)
            call SetUnitAcquireRange(cv_unit[i], 0.0)
        else
            set cv_unit[i] = CreateUnit(Player(0), 'hhou', x, y - 10.0, 270.0)
        endif
        set i = i + 1
    endloop
    set cv_tag = CreateTextTag()
    call SetTextTagPos(cv_tag, -600.0, 330.0, 0.0)
    call SetTextTagVisibility(cv_tag, true)
    call TimerStart(CreateTimer(), 0.02, true, function CV_Tick)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1050.0, 0.0)
    call SetCameraPosition(0.0, 40.0)
    call IP_Begin(60.0)
endfunction
