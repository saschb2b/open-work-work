// #2939: UnitRemoveAbility(u, 'Amov') and UnitAddAbility(u, 'Amov'). Lost Temple's creeps are removed first.
// Lanes 700 apart from (-3700, -2880), each with a paused Ogre 110 east of it:
//   a Footman, untouched; b Footman, c Rifleman, d Peasant without Amov; e Footman that loses it at 1.0 s of a walk and
//   gets UnitAddAbility at 4 s; f Scout Tower, g Serpent Ward given Amov; h a Footman without it, for the far lane.
// "PROBE api" rows: GetUnitAbilityLevel before and after, the call's answer, IsUnitType GROUND, GetUnitMoveSpeed.
// "PROBE orders" rows: the answers of move, smart at the ground, patrol, follow (smart at a friend), hold, attack-move,
// attack. "PROBE at" rows every second: place, facing, order and the Ogre's life loss.
// globals
//     unit array rm_u
//     unit array rm_foe
//     integer rm_tick = 0
// endglobals

function RM_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function RM_X takes integer n returns real
    return -3700.0 + 700.0 * ModuloInteger(n, 4)
endfunction

function RM_Y takes integer n returns real
    return -3400.0 + 500.0 * (n / 4)
endfunction

function RM_Name takes integer n returns string
    return SubString("abcdefgh", n, n + 1)
endfunction

function RM_Set takes integer n, boolean add returns nothing
    local integer before = GetUnitAbilityLevel(rm_u[n], 'Amov')
    local boolean ok
    if add then
        set ok = UnitAddAbility(rm_u[n], 'Amov')
    else
        set ok = UnitRemoveAbility(rm_u[n], 'Amov')
    endif
    call Preload("PROBE api " + RM_Name(n) + " add " + RM_Bool(add) + " " + I2S(before) + ">" + I2S(GetUnitAbilityLevel(rm_u[n], 'Amov')) + " answer " + RM_Bool(ok) + " ground " + RM_Bool(IsUnitType(rm_u[n], UNIT_TYPE_GROUND)) + " speed " + I2S(R2I(GetUnitMoveSpeed(rm_u[n]))) + " order " + I2S(GetUnitCurrentOrder(rm_u[n])))
endfunction

function RM_Orders takes integer n returns nothing
    local unit u = rm_u[n]
    local real x = RM_X(n)
    local real y = RM_Y(n) + 200.0
    local string s = "PROBE orders " + RM_Name(n)
    set s = s + " move " + RM_Bool(IssuePointOrder(u, "move", x, y)) + " order " + I2S(GetUnitCurrentOrder(u))
    set s = s + " smart " + RM_Bool(IssuePointOrder(u, "smart", x, y)) + " patrol " + RM_Bool(IssuePointOrder(u, "patrol", x, y))
    set s = s + " follow " + RM_Bool(IssueTargetOrder(u, "smart", rm_u[0])) + " hold " + RM_Bool(IssueImmediateOrder(u, "holdposition"))
    set s = s + " amove " + RM_Bool(IssuePointOrder(u, "attack", x, y)) + " order " + I2S(GetUnitCurrentOrder(u))
    call IssueImmediateOrder(u, "stop")
    call Preload(s)
endfunction

function RM_Log takes nothing returns nothing
    local integer n = 0
    local string s
    loop
        exitwhen n > 7
        set s = "PROBE at " + I2S(rm_tick) + " " + RM_Name(n) + " " + I2S(R2I(GetUnitX(rm_u[n]) - RM_X(n) + 1000.5) - 1000) + "," + I2S(R2I(GetUnitY(rm_u[n]) - RM_Y(n) + 1000.5) - 1000)
        set s = s + " faces " + I2S(R2I(GetUnitFacing(rm_u[n]) + 0.5)) + " order " + I2S(GetUnitCurrentOrder(rm_u[n]))
        if rm_foe[n] != null then
            set s = s + " hurt " + RM_Bool(GetWidgetLife(rm_foe[n]) < GetUnitState(rm_foe[n], UNIT_STATE_MAX_LIFE))
        endif
        call Preload(s)
        set n = n + 1
    endloop
endfunction

function RM_Tick takes nothing returns nothing
    local integer n = 0
    set rm_tick = rm_tick + 1
    if rm_tick == 1 then
        call RM_Set(1, false)
        call RM_Set(1, false)
        call RM_Set(2, false)
        call RM_Set(3, false)
        call RM_Set(5, true)
        call RM_Set(6, true)
        call RM_Set(7, false)
        loop
            exitwhen n > 7
            if n != 4 then
                call RM_Orders(n)
            endif
            set n = n + 1
        endloop
        call IssuePointOrder(rm_u[4], "move", RM_X(4) + 600.0, RM_Y(4))
    elseif rm_tick == 2 then
        call RM_Log()
        call RM_Set(4, false)
        loop
            exitwhen n > 7
            if n != 4 then
                set rm_foe[n] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', RM_X(n) + 110.0, RM_Y(n), 180.0)
                call SetUnitPathing(rm_foe[n], false)
                call SetUnitX(rm_foe[n], RM_X(n) + 110.0)
                call SetUnitY(rm_foe[n], RM_Y(n))
                call PauseUnit(rm_foe[n], true)
                call Preload("PROBE attack " + RM_Name(n) + " " + RM_Bool(IssueTargetOrder(rm_u[n], "attack", rm_foe[n])) + " order " + I2S(GetUnitCurrentOrder(rm_u[n])))
            endif
            set n = n + 1
        endloop
    elseif rm_tick == 5 then
        call RM_Log()
        call RM_Set(4, true)
        call RM_Set(1, true)
        call Preload("PROBE again e move " + RM_Bool(IssuePointOrder(rm_u[4], "move", RM_X(4) + 600.0, RM_Y(4))) + " order " + I2S(GetUnitCurrentOrder(rm_u[4])))
        call SetUnitFacing(rm_u[1], 180.0)
        call SetUnitFacing(rm_u[2], 180.0)
        call SetUnitFacing(rm_u[6], 180.0)
    elseif rm_tick == 8 then
        call RM_Log()
        call SetUnitPosition(rm_u[2], RM_X(2), RM_Y(2) - 100.0)
        call SetUnitMoveSpeed(rm_u[1], 300.0)
        call Preload("PROBE speed b move " + RM_Bool(IssuePointOrder(rm_u[1], "move", RM_X(1), RM_Y(1) + 100.0)))
        call RM_Log()
        call Preload("PROBE done S end")
        call PreloadGenEnd("remove-move.txt")
        call PauseTimer(GetExpiredTimer())
    else
        call RM_Log()
    endif
endfunction

function RM_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function RM_Remove)
    call DestroyGroup(g)
    set rm_u[0] = CreateUnit(Player(0), 'hfoo', RM_X(0), RM_Y(0), 270.0)
    set rm_u[1] = CreateUnit(Player(0), 'hfoo', RM_X(1), RM_Y(1), 270.0)
    set rm_u[2] = CreateUnit(Player(0), 'hrif', RM_X(2), RM_Y(2), 270.0)
    set rm_u[3] = CreateUnit(Player(0), 'hpea', RM_X(3), RM_Y(3), 270.0)
    set rm_u[4] = CreateUnit(Player(0), 'hfoo', RM_X(4), RM_Y(4), 270.0)
    set rm_u[5] = CreateUnit(Player(0), 'hgtw', RM_X(5), RM_Y(5), 270.0)
    set rm_u[6] = CreateUnit(Player(0), 'osp2', RM_X(6), RM_Y(6), 270.0)
    set rm_u[7] = CreateUnit(Player(0), 'hfoo', RM_X(7), RM_Y(7), 270.0)
    call TimerStart(CreateTimer(), 1.0, true, function RM_Tick)
endfunction
