// PROBE (#3002): a Footman on land that sends itself aboard its player's Transport Ship ("smart" or "board"), and the ship's own
// "load" at one: who goes where, and the order events. The ship's place is the first deep water with land 640 beside it.
// Places are relative to the ship's first one. Rows as in zeppelin-fetch.j; "in" also tells the ground: w walkable, f floatable.
// Run: tools/oww.py parity ship-fetch --ensure --timeout 600 --stock "Maps/(2)PlunderIsle.w3m"
//
// globals
//     integer shf_case = 0
//     integer shf_tick = 0
//     unit shf_a = null
//     unit array shf_u
//     integer shf_n = 0
//     real shf_x = -250.0
//     real shf_y = 3000.0
//     timer shf_clock = null
//     string shf_last = ""
//     string shf_said = ""
//     boolean shf_quiet = true
//     real shf_cx = 0.0
//     real shf_lx = 0.0
//     real shf_ly = 0.0
//     boolean shf_found = false
// endglobals

function SHF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SHF_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SHF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ship-fetch.txt")
endfunction

function SHF_Log takes string s returns nothing
    call Preload("PROBE " + I2S(shf_case) + " t=" + I2S(R2I(TimerGetElapsed(shf_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function SHF_Name takes unit u returns string
    local integer i = 0
    if u == null then
        return "none"
    elseif u == shf_a then
        return "holder"
    endif
    loop
        exitwhen i == shf_n
        if u == shf_u[i] then
            return "u" + I2S(i)
        endif
        set i = i + 1
    endloop
    return "other"
endfunction

function SHF_Order takes nothing returns nothing
    local string s = "o "
    if shf_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call SHF_Log(s + SHF_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()) + " at " + SHF_Name(GetOrderTargetUnit()))
endfunction

function SHF_On takes player p, playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, function SHF_Order)
    set t = null
endfunction

function SHF_State takes nothing returns string
    local string s = "s " + I2S(GetUnitCurrentOrder(shf_a)) + " in"
    local integer i = 0
    loop
        exitwhen i == shf_n
        if IsUnitInTransport(shf_u[i], shf_a) then
            set s = s + " u" + I2S(i)
        endif
        set i = i + 1
    endloop
    set s = s + " now"
    set i = 0
    loop
        exitwhen i == shf_n
        set s = s + " " + I2S(GetUnitCurrentOrder(shf_u[i]))
        set i = i + 1
    endloop
    return s
endfunction

function SHF_Look takes nothing returns nothing
    local string s
    if shf_quiet then
        return
    endif
    set s = SHF_State()
    if s != shf_last then
        set shf_last = s
        call SHF_Log(s)
    endif
endfunction

function SHF_Place takes unit u returns string
    return I2S(R2I(GetUnitX(u) - shf_x)) + "," + I2S(R2I(GetUnitY(u) - shf_y))
endfunction

function SHF_Wipe takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SHF_Tidy takes nothing returns nothing
    local group g = CreateGroup()
    loop
        exitwhen shf_n == 0
        set shf_n = shf_n - 1
        call RemoveUnit(shf_u[shf_n])
    endloop
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SHF_Wipe)
    call DestroyGroup(g)
    set g = null
endfunction

function SHF_Make takes integer id, real x, real y returns nothing
    set shf_u[shf_n] = CreateUnit(Player(0), id, shf_x + x, shf_y + y, 0.0)
    set shf_n = shf_n + 1
endfunction

function SHF_Send takes integer i, string order returns nothing
    set shf_said = shf_said + " " + SHF_B(IssueTargetOrder(shf_u[i], order, shf_a))
endfunction

function SHF_Walk takes real x, real y returns boolean
    return not IsTerrainPathable(x, y, PATHING_TYPE_WALKABILITY)
endfunction

function SHF_Sea takes real x, real y returns boolean
    return not SHF_Walk(x, y) and not IsTerrainPathable(x, y, PATHING_TYPE_FLOATABILITY)
endfunction

function SHF_Room takes real x, real y, boolean sea returns boolean
    local integer i = 0
    local real a
    local real b
    loop
        exitwhen i == 9
        set a = x + 128.0 * (ModuloInteger(i, 3) - 1)
        set b = y + 128.0 * (i / 3 - 1)
        if sea and not SHF_Sea(a, b) then
            return false
        elseif not sea and not SHF_Walk(a, b) then
            return false
        endif
        set i = i + 1
    endloop
    return true
endfunction

function SHF_Spot takes real x, real y returns nothing
    if shf_found or not SHF_Room(x, y, true) then
        return
    endif
    if SHF_Room(x + 640.0, y, false) then
        set shf_lx = 640.0
    elseif SHF_Room(x - 640.0, y, false) then
        set shf_lx = -640.0
    elseif SHF_Room(x, y + 640.0, false) then
        set shf_ly = 640.0
    elseif SHF_Room(x, y - 640.0, false) then
        set shf_ly = -640.0
    else
        return
    endif
    set shf_x = x
    set shf_y = y
    set shf_found = true
endfunction

function SHF_Column takes nothing returns nothing
    local rect r = GetWorldBounds()
    local real y = GetRectMinY(r) + 1024.0
    loop
        exitwhen y > GetRectMaxY(r) - 1024.0 or shf_found
        call SHF_Spot(shf_cx, y)
        set y = y + 128.0
    endloop
    set r = null
endfunction

function SHF_Scan takes nothing returns nothing
    local rect r = GetWorldBounds()
    local real x = GetRectMinX(r) + 1024.0
    loop
        exitwhen x > GetRectMaxX(r) - 1024.0 or shf_found
        set shf_cx = x
        call ExecuteFunc("SHF_Column")
        set x = x + 128.0
    endloop
    set r = null
endfunction

// The units of a case. They stand for a second before the orders.
function SHF_Scene takes nothing returns boolean
    local integer c = shf_case
    if c > 6 then
        return false
    endif
    set shf_a = CreateUnit(Player(0), 'hbot', shf_x, shf_y, 0.0)
    if c == 4 then
        call SHF_Make('hfoo', shf_lx * 1.5, shf_ly * 1.5)
    else
        call SHF_Make('hfoo', shf_lx, shf_ly)
    endif
    if c == 5 then
        call SHF_Make('hfoo', shf_lx * 1.4, shf_ly * 1.4)
    endif
    if c == 6 then
        call IssuePointOrder(shf_a, "move", shf_x - shf_lx * 2.0, shf_y - shf_ly * 2.0)
    endif
    return true
endfunction

// The orders of a case, at 0 s.
function SHF_Orders takes nothing returns nothing
    local integer c = shf_case
    if c == 2 then
        call SHF_Send(0, "board")
    elseif c == 3 then
        set shf_said = shf_said + " " + SHF_B(IssueTargetOrder(shf_a, "load", shf_u[0]))
    else
        call SHF_Send(0, "smart")
    endif
    if c == 5 then
        call SHF_Send(1, "smart")
    endif
endfunction

function SHF_Then takes nothing returns nothing
endfunction

function SHF_Tick takes nothing returns nothing
    set shf_tick = shf_tick + 1
    if shf_tick == 2 then
        set shf_said = "r"
        set shf_last = ""
        call TimerStart(shf_clock, 1000.0, false, null)
        set shf_quiet = false
        call SHF_Orders()
        call SHF_Log(shf_said)
        call SHF_Look()
    elseif shf_tick == 3 then
        call SHF_Then()
    endif
    if shf_tick >= 3 and shf_tick <= 18 then
        call SHF_Log("at " + SHF_Place(shf_a) + " " + SHF_Place(shf_u[0]))
    endif
    if shf_tick == 19 then
        set shf_quiet = true
        call SHF_Tidy()
    endif
    if shf_tick == 20 or shf_case == 0 then
        set shf_tick = 0
        set shf_case = shf_case + 1
        if not SHF_Scene() then
            call PauseTimer(GetExpiredTimer())
            call SHF_End()
        endif
    endif
endfunction

function SHF_Run takes nothing returns nothing
    set shf_clock = CreateTimer()
    call SHF_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call SHF_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call SHF_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call SHF_On(Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call SHF_Scan()
    call Preload("PROBE 0 found " + SHF_B(shf_found) + " " + I2S(R2I(shf_x)) + "," + I2S(R2I(shf_y)) + " land " + I2S(R2I(shf_lx)) + "," + I2S(R2I(shf_ly)))
    call TimerStart(CreateTimer(), 0.02, true, function SHF_Look)
    call TimerStart(CreateTimer(), 0.5, true, function SHF_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SHF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SHF_Run)
endfunction
