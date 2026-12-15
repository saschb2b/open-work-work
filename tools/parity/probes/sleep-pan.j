// #2537. Lost Temple. Keep edge scrolling off for native disk audio captures.
// Compare the active snore after each move, excluding the opening cast.
// globals
//     unit target = null
//     unit caster = null
//     integer step = 0
//     real array offset
// endglobals
function SleepStep takes nothing returns nothing
    local integer k = ModuloInteger(step, 7)
    if step == 0 then
        call IssueTargetOrder(caster, "sleep", target)
    elseif step <= 7 then
        call SetUnitX(target, 1280.0 + offset[k])
        call Preload("PROBE step " + I2S(step) + " " + R2S(GetUnitX(target)) + " " + I2S(GetUnitAbilityLevel(target, 'BUsl')))
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("sleep-pan.txt")
        call PauseTimer(GetExpiredTimer())
    endif
    set step = step + 1
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer p = 0
    local unit u
    loop
        exitwhen p > 27
        call GroupEnumUnitsOfPlayer(g, Player(p), null)
        loop
            set u = FirstOfGroup(g)
            exitwhen u == null
            call GroupRemoveUnit(g, u)
            call RemoveUnit(u)
        endloop
        set p = p + 1
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call StopMusic(false)
    call ClearMapMusic()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SuspendTimeOfDay(true)
    call StopSoundBJ(bj_dayAmbientSound, false)
    call StopSoundBJ(bj_nightAmbientSound, false)
    call SetCameraPosition(1280.0, -6848.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000.0, 0.0)
    set caster = CreateUnit(Player(0), 'Udre', 1136.0, -6848.0, 0.0)
    call SetHeroLevel(caster, 7, false)
    call UnitAddAbility(caster, 'AUsl')
    call SetUnitAbilityLevel(caster, 'AUsl', 3)
    set target = CreateUnit(Player(1), 'hfoo', 1364.0, -6848.0, 180.0)
    call PauseUnit(target, true)
    set offset[1] = 84.0
    set offset[2] = -84.0
    set offset[3] = 336.0
    set offset[4] = -336.0
    set offset[5] = 672.0
    set offset[6] = -672.0
    call TimerStart(CreateTimer(), 2.0, true, function SleepStep)
endfunction
