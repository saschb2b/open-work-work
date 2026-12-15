// #1635. A mate crosses a long follow south of its Footman, another walks away from
// a near follower slowed so it cannot cover its 129-unit walk-in before the first look.
// Rows give elapsed hundredths, follower x/y and mate x/y relative to the follower's start.
// globals
//     unit array fc_u
//     unit array fc_m
//     integer fc_t = 0
// endglobals

function Fc_Row takes integer i, real x, real y returns nothing
    local string u = I2S(R2I(GetUnitX(fc_u[i]) - x)) + " " + I2S(R2I(GetUnitY(fc_u[i]) - y))
    local string m = I2S(R2I(GetUnitX(fc_m[i]) - x)) + " " + I2S(R2I(GetUnitY(fc_m[i]) - y))
    call Preload("PROBE f" + I2S(i) + " p " + I2S(fc_t * 4) + " " + u + " " + m)
endfunction

function Fc_Tick takes nothing returns nothing
    set fc_t = fc_t + 1
    if fc_t == 5 then
        call IssuePointOrder(fc_m[1], "move", -2600.0, -4020.0)
        call IssuePointOrder(fc_m[2], "move", -1500.0, -3900.0)
        call IssuePointOrder(fc_m[3], "move", -2600.0, -5020.0)
    endif
    call Fc_Row(0, -3700.0, -1200.0)
    call Fc_Row(1, -2600.0, -2900.0)
    call Fc_Row(2, -1500.0, -2900.0)
    call Fc_Row(3, -2600.0, -4600.0)
    if fc_t == 175 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-cross.txt")
    endif
endfunction

function Fc_Go takes nothing returns nothing
    call IssueTargetOrder(fc_u[0], "move", fc_m[0])
    call IssueTargetOrder(fc_u[1], "move", fc_m[1])
    call IssueTargetOrder(fc_u[2], "move", fc_m[2])
    call IssueTargetOrder(fc_u[3], "move", fc_m[3])
    call IssuePointOrder(fc_m[0], "move", -2900.0, -2000.0)
    call TimerStart(CreateTimer(), 0.04, true, function Fc_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set fc_u[0] = CreateUnit(Player(0), 'hfoo', -3700.0, -1200.0, 270.0)
    set fc_m[0] = CreateUnit(Player(0), 'hfoo', -3700.0, -2000.0, 0.0)
    set fc_u[1] = CreateUnit(Player(0), 'hfoo', -2600.0, -2900.0, 270.0)
    call SetUnitMoveSpeed(fc_u[1], 150.0)
    set fc_m[1] = CreateUnit(Player(0), 'hfoo', -2600.0, -3220.0, 270.0)
    set fc_u[2] = CreateUnit(Player(0), 'hfoo', -1500.0, -2900.0, 270.0)
    set fc_m[2] = CreateUnit(Player(0), 'hfoo', -1500.0, -3100.0, 270.0)
    set fc_u[3] = CreateUnit(Player(0), 'hfoo', -2600.0, -4600.0, 270.0)
    call SetUnitMoveSpeed(fc_u[3], 150.0)
    set fc_m[3] = CreateUnit(Player(0), 'hfoo', -2600.0, -4920.0, 270.0)
    call TimerStart(CreateTimer(), 1.0, false, function Fc_Go)
endfunction
