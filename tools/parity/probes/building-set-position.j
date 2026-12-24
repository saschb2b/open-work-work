// Where SetUnitPosition, SetUnitPositionLoc, SetUnitX and SetUnitY put a building (#3143). One case at a time on open flat
// ground: a building of Player 0 stands somewhere, a native asks for another place, and the row tells where it stands
// right after the call and one second later. "beside" cases have a second building or a paused Footman there.
// Row: the case, the type, the place it was made at, the place asked for, where it stands, where after 1 s, and where the
// other thing stands then.
// Run: tools/oww.py parity building-set-position --ensure --timeout 600 --stock MAP (a flat map)
//
// globals
//     integer bsp_step = 0
//     integer bsp_phase = 0
//     unit bsp_u = null
//     unit bsp_other = null
//     string bsp_log = ""
//     timer bsp_clock = null
//     boolean bsp_wait = false
// endglobals

function BSP_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BSP_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function BSP_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("building-set-position.txt")
endfunction

function BSP_At takes unit u returns string
    return R2SW(GetUnitX(u), 1, 1) + "," + R2SW(GetUnitY(u), 1, 1)
endfunction

function BSP_Make takes integer id, real x, real y returns nothing
    set bsp_u = CreateUnit(Player(0), id, x, y, 270.0)
endfunction

function BSP_Other takes integer id, real x, real y returns nothing
    set bsp_other = CreateUnit(Player(0), id, x, y, 270.0)
    call PauseUnit(bsp_other, true)
endfunction

function BSP_Ask takes string name, real x, real y returns nothing
    set bsp_log = name + " " + UnitId2String(GetUnitTypeId(bsp_u)) + " " + BSP_At(bsp_u) + " asked " + R2SW(x, 1, 1) + "," + R2SW(y, 1, 1)
    call SetUnitPosition(bsp_u, x, y)
    set bsp_log = bsp_log + " stands " + BSP_At(bsp_u)
endfunction

function BSP_AskXY takes string name, real x, real y returns nothing
    set bsp_log = name + " " + UnitId2String(GetUnitTypeId(bsp_u)) + " " + BSP_At(bsp_u) + " asked " + R2SW(x, 1, 1) + "," + R2SW(y, 1, 1)
    call SetUnitX(bsp_u, x)
    call SetUnitY(bsp_u, y)
    set bsp_log = bsp_log + " stands " + BSP_At(bsp_u)
endfunction

function BSP_Open takes integer id, integer k returns nothing
    call BSP_Make(id, 0.0, 0.0)
    if k == 0 then
        call BSP_Ask("open", 1016.0, -1087.0)
    elseif k == 1 then
        call BSP_Ask("open", -1016.0, 1087.0)
    elseif k == 2 then
        call BSP_Ask("open", 700.5, 740.2)
    else
        call BSP_Ask("open", -735.0, -801.0)
    endif
endfunction

function BSP_Type takes integer k returns integer
    if k == 0 then
        return 'hhou'
    elseif k == 1 then
        return 'hlum'
    elseif k == 2 then
        return 'hbar'
    elseif k == 3 then
        return 'htow'
    elseif k == 4 then
        return 'uzig'
    elseif k == 5 then
        return 'ugol'
    elseif k == 6 then
        return 'ngol'
    endif
    return 'unpl'
endfunction

function BSP_Case takes integer n returns boolean
    local location l
    set bsp_other = null
    set bsp_wait = false
    if n < 32 then
        call BSP_Open(BSP_Type(n / 4), ModuloInteger(n, 4))
    elseif n < 36 then
        call BSP_Make('hhou', 0.0, 0.0)
        call BSP_Other('hhou', 640.0, 640.0)
        call BSP_Ask("farm", 640.0 + 64.0 * (n - 32), 640.0)
    elseif n < 40 then
        call BSP_Make('hhou', 0.0, 0.0)
        call BSP_Other('hhou', -640.0, 640.0)
        call BSP_Ask("farm", -640.0, 640.0 + 64.0 * (n - 36))
    elseif n < 44 then
        call BSP_Make('hbar', 0.0, 0.0)
        call BSP_Other('hhou', 640.0, -640.0)
        call BSP_Ask("farm", 640.0 - 128.0 * (n - 40), -640.0)
    elseif n < 48 then
        call BSP_Make('hhou', 0.0, 0.0)
        call BSP_Other('hfoo', -640.0, -640.0)
        call BSP_Ask("footman", -640.0 + 64.0 * (n - 44), -640.0)
    elseif n < 54 then
        call BSP_Make('hbar', 640.0, 640.0)
        call BSP_Ask("self", 640.0 + 32.0 * (n - 48), 640.0 + 32.0 * (n - 48))
    elseif n == 54 then
        call BSP_Make('hhou', 0.0, 0.0)
        set l = Location(1016.0, -1087.0)
        set bsp_log = "loc hhou " + BSP_At(bsp_u) + " asked 1016.0,-1087.0"
        call SetUnitPositionLoc(bsp_u, l)
        set bsp_log = bsp_log + " stands " + BSP_At(bsp_u)
        call RemoveLocation(l)
    elseif n == 55 then
        call BSP_Make('hhou', 0.0, 0.0)
        call BSP_AskXY("xy", 1016.0, -1087.0)
    elseif n == 56 then
        call BSP_Make('hhou', 0.0, 0.0)
        call BSP_Other('hhou', 640.0, 640.0)
        call BSP_AskXY("xy-farm", 640.0, 640.0)
    elseif n == 57 then
        call BSP_Make('etol', 0.0, 0.0)
        call BSP_Ask("rooted", 1016.0, -1087.0)
    elseif n == 58 then
        call BSP_Make('etol', 0.0, 0.0)
        call IssueImmediateOrder(bsp_u, "unroot")
        set bsp_wait = true
    elseif n == 59 then
        call BSP_Make('hhou', 0.0, 0.0)
        call BSP_Ask("edge", 90000.0, 640.0)
    elseif n == 60 then
        call BSP_Make('hhou', 0.0, 0.0)
        call BSP_Ask("edge", 640.0, -90000.0)
    elseif n == 61 then
        call BSP_Make('hbar', 0.0, 0.0)
        call BSP_Ask("edge", -90000.0, -90000.0)
    elseif n == 62 then
        call BSP_Make('hhou', 0.0, 0.0)
        call PauseUnit(bsp_u, true)
        call BSP_Ask("paused", 1016.0, -1087.0)
    elseif n == 63 then
        call BSP_Make('hhou', 0.0, 0.0)
        call ShowUnit(bsp_u, false)
        call BSP_Ask("hidden", 1016.0, -1087.0)
    else
        return false
    endif
    return true
endfunction

function BSP_Tick takes nothing returns nothing
    if bsp_phase == 0 then
        if not BSP_Case(bsp_step) then
            call BSP_End()
            return
        endif
        set bsp_phase = 1
        if bsp_wait then
            call TimerStart(bsp_clock, 4.0, false, function BSP_Tick)
        else
            call TimerStart(bsp_clock, 1.0, false, function BSP_Tick)
        endif
        return
    endif
    if bsp_wait then
        set bsp_wait = false
        call BSP_Ask("uprooted", 1016.0, -1087.0)
        call TimerStart(bsp_clock, 1.0, false, function BSP_Tick)
        return
    endif
    set bsp_log = bsp_log + " later " + BSP_At(bsp_u)
    if bsp_other != null then
        set bsp_log = bsp_log + " other " + BSP_At(bsp_other)
        call RemoveUnit(bsp_other)
    endif
    call RemoveUnit(bsp_u)
    call Preload("PROBE " + I2S(bsp_step) + " " + bsp_log)
    set bsp_step = bsp_step + 1
    set bsp_phase = 0
    call TimerStart(bsp_clock, 0.2, false, function BSP_Tick)
endfunction

function BSP_Run takes nothing returns nothing
    set bsp_clock = CreateTimer()
    call BSP_Tick()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function BSP_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function BSP_Run)
endfunction
