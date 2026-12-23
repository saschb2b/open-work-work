// PROBE (#3299): where a Goblin Zeppelin over a building lets its units out, and what stays on the ground when a script
// removes a gold mine, an Entangled Gold Mine or a Barracks. Places are relative to the building's.
// Cases 0 to 2: the building is removed, then a new Footman is created on its middle after so many seconds and removed again;
// "near" lists the units within 400. Cases 3 to 8: three units fly over the building and leave one after the other.
// Run: tools/oww.py parity hold-over-building --ensure --timeout 300
//
// globals
//     integer hob_case = -1
//     integer hob_step = 0
//     unit hob_z = null
//     unit hob_b = null
//     unit array hob_u
//     real hob_x = 0.0
//     real hob_y = 0.0
//     timer hob_t = null
//     string hob_near = ""
// endglobals

function HOB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function HOB_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function HOB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("hold-over-building.txt")
endfunction

function HOB_Log takes string s returns nothing
    call Preload("PROBE " + I2S(hob_case) + " " + s)
endfunction

function HOB_At takes unit u returns string
    return "(" + I2S(R2I(GetUnitX(u) - hob_x)) + "," + I2S(R2I(GetUnitY(u) - hob_y)) + ")"
endfunction

function HOB_Near takes nothing returns nothing
    local unit u = GetEnumUnit()
    set hob_near = hob_near + " " + UnitId2String(GetUnitTypeId(u)) + HOB_At(u)
    if IsUnitHidden(u) then
        set hob_near = hob_near + "hidden"
    endif
    set u = null
endfunction

function HOB_List takes string s returns nothing
    local group g = CreateGroup()
    set hob_near = ""
    call GroupEnumUnitsInRange(g, hob_x, hob_y, 400.0, null)
    call ForGroup(g, function HOB_Near)
    call HOB_Log(s + " near" + hob_near)
    call DestroyGroup(g)
    set g = null
endfunction

function HOB_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set hob_b = GetEnumUnit()
    endif
endfunction

function HOB_Place takes integer i returns nothing
    set hob_y = 3008.0
    if i > 3 then
        set hob_y = -1536.0
        set i = i - 4
    endif
    set hob_x = 4736.0 - 2496.0 * i
endfunction

function HOB_Try takes string s returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', hob_x, hob_y, 0.0)
    call HOB_Log("after " + s + " a Footman at " + HOB_At(u))
    call RemoveUnit(u)
    set u = null
endfunction

function HOB_Sweep takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function HOB_Clean takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRange(g, hob_x, hob_y, 900.0, null)
    call ForGroup(g, function HOB_Sweep)
    call DestroyGroup(g)
    set g = null
endfunction

function HOB_Building takes nothing returns integer
    if hob_case == 3 or hob_case == 6 then
        return 'hbar'
    elseif hob_case == 4 or hob_case == 7 then
        return 'ngol'
    endif
    return 'hhou'
endfunction

function HOB_Next takes nothing returns nothing
    local real wait = 0.0
    local group g
    set hob_step = hob_step + 1
    if hob_case < 0 then
        set hob_step = 0
    elseif hob_case < 3 then
        if hob_step == 1 then
            if hob_case == 1 then
                set g = CreateGroup()
                call GroupEnumUnitsInRange(g, hob_x, hob_y, 600.0, null)
                call ForGroup(g, function HOB_FindMine)
                call DestroyGroup(g)
                set g = null
            endif
            call HOB_List("before")
            call RemoveUnit(hob_b)
            call HOB_Try("0")
            call HOB_List("at once")
            set wait = 0.1
        elseif hob_step == 2 then
            call HOB_Try("0.1")
            set wait = 0.9
        elseif hob_step == 3 then
            call HOB_Try("1")
            call HOB_List("1 s")
            set wait = 3.0
        elseif hob_step == 4 then
            call HOB_Try("4")
            set wait = 8.0
        elseif hob_step == 5 then
            call HOB_Try("12")
            call HOB_List("12 s")
        endif
    else
        if hob_step == 1 then
            call IssueTargetOrder(hob_z, "load", hob_u[1])
            set wait = 2.0
        elseif hob_step == 2 then
            call IssueTargetOrder(hob_z, "load", hob_u[2])
            set wait = 2.0
        elseif hob_step == 3 then
            set hob_b = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), HOB_Building(), hob_x, hob_y, 270.0)
            call SetUnitPosition(hob_z, hob_x, hob_y)
            call HOB_Log("building at " + HOB_At(hob_b) + " zeppelin at " + HOB_At(hob_z) + " aboard " + HOB_B(IsUnitInTransport(hob_u[0], hob_z)) + HOB_B(IsUnitInTransport(hob_u[1], hob_z)) + HOB_B(IsUnitInTransport(hob_u[2], hob_z)))
            set wait = 1.0
        elseif hob_step < 7 then
            call IssueTargetOrder(hob_z, "unload", hob_u[hob_step - 4])
            set wait = 1.0
        elseif hob_step == 7 then
            call HOB_Log(UnitId2String(GetUnitTypeId(hob_u[0])) + HOB_At(hob_u[0]) + " " + UnitId2String(GetUnitTypeId(hob_u[1])) + HOB_At(hob_u[1]) + " " + UnitId2String(GetUnitTypeId(hob_u[2])) + HOB_At(hob_u[2]) + " zeppelin" + HOB_At(hob_z))
        endif
    endif
    if wait == 0.0 then
        if hob_case >= 0 then
            call HOB_Clean()
        endif
        set hob_case = hob_case + 1
        set hob_step = 0
        if hob_case > 8 then
            call HOB_End()
            return
        endif
        call HOB_Place(hob_case - (hob_case / 7) * 7)
        call HOB_Clean()
        if hob_case < 2 then
            set hob_b = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', hob_x, hob_y, 270.0)
            call SetResourceAmount(hob_b, 5000)
            set wait = 2.0
            if hob_case == 1 then
                call IssueTargetOrder(CreateUnit(Player(0), 'etol', hob_x, hob_y + 640.0, 270.0), "entangleinstant", hob_b)
                set wait = 6.0
            endif
        elseif hob_case == 2 then
            set hob_b = CreateUnit(Player(0), 'hbar', hob_x, hob_y, 270.0)
            set wait = 2.0
        else
            set hob_z = CreateUnit(Player(0), 'nzep', hob_x, hob_y, 0.0)
            set hob_u[0] = CreateUnit(Player(0), 'hfoo', hob_x + 100.0, hob_y, 0.0)
            set hob_u[1] = CreateUnit(Player(0), 'ogru', hob_x, hob_y + 100.0, 0.0)
            set hob_u[2] = CreateUnit(Player(0), 'ewsp', hob_x - 100.0, hob_y, 0.0)
            if hob_case > 5 then
                call RemoveUnit(hob_u[0])
                call RemoveUnit(hob_u[2])
                set hob_u[0] = CreateUnit(Player(0), 'hpea', hob_x + 100.0, hob_y, 0.0)
                set hob_u[2] = CreateUnit(Player(0), 'hrif', hob_x - 100.0, hob_y, 0.0)
            endif
            call IssueTargetOrder(hob_z, "load", hob_u[0])
            set wait = 2.0
        endif
    endif
    call TimerStart(hob_t, wait, false, function HOB_Next)
endfunction

function HOB_Run takes nothing returns nothing
    set hob_t = CreateTimer()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call HOB_Next()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function HOB_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function HOB_Run)
endfunction
