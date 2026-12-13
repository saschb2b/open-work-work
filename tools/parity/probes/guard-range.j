// #1114. Flat map, midnight, four lanes. One awake guard and a sleeping troll behind it.
// Lanes 0..2 are a golem versus Peasant, Footman and Knight. Lane 3 is an Ogre versus Peasant.
// Log lane, requested separation, target x, guard x, troll sleep state and x, guard order.
// globals
// unit array guard
// unit array sleeper
// unit array target
// integer array gaps
// integer scene = 0
// integer phase = 0
// endglobals
function Step takes nothing returns nothing
    local integer i = 0
    local real y
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local integer g
    local integer t
    local string state
    loop
        exitwhen i == 4
        set y = -2400. + i*1600.
        if phase == 0 then
            set g = 'ngst'
            if i == 3 then
                set g = 'nogr'
            endif
            set guard[i] = CreateUnit(n, g, 0., y, 0.)
            call UnitAddSleep(guard[i], false)
            call SetUnitAcquireRange(guard[i], 500.)
            set sleeper[i] = CreateUnit(n, 'nftb', -384., y, 0.)
        elseif phase == 1 then
            set t = 'hpea'
            if i == 1 then
                set t = 'hfoo'
            elseif i == 2 then
                set t = 'hkni'
            endif
            set target[i] = CreateUnit(Player(0), t, I2R(gaps[scene]), y, 180.)
            call PauseUnit(target[i], true)
        else
            set state = "awake"
            if UnitIsSleeping(sleeper[i]) then
                set state = "asleep"
            endif
            call Preload("PROBE " + I2S(i) + " " + I2S(gaps[scene]) + " " + I2S(R2I(GetUnitX(target[i]))) + " " + I2S(R2I(GetUnitX(guard[i]))) + " " + state + " " + I2S(R2I(GetUnitX(sleeper[i]))) + " " + I2S(GetUnitCurrentOrder(guard[i])))
            call RemoveUnit(target[i])
            call RemoveUnit(guard[i])
            call RemoveUnit(sleeper[i])
        endif
        set i = i+1
    endloop
    set phase = phase+1
    if phase == 3 then
        set scene = scene+1
        set phase = 0
        if gaps[scene] == 0 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("guard-range.txt")
        endif
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.)
    call SuspendTimeOfDay(true)
    set gaps[0] = 450
    set gaps[1] = 499
    set gaps[2] = 500
    set gaps[3] = 501
    set gaps[4] = 515
    set gaps[5] = 516
    set gaps[6] = 517
    set gaps[7] = 530
    set gaps[8] = 531
    set gaps[9] = 532
    set gaps[10] = 533
    set gaps[11] = 547
    set gaps[12] = 548
    set gaps[13] = 549
    set gaps[14] = 562
    set gaps[15] = 563
    set gaps[16] = 564
    set gaps[17] = 565
    set gaps[18] = 580
    set gaps[19] = 600
    call TimerStart(CreateTimer(), 1., true, function Step)
endfunction
