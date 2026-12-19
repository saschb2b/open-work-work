// PROBE (issue #3073): EVENT_PLAYER_UNIT_LOADED and EVENT_UNIT_LOADED in 1.29.2, for every kind of hold. The map's own
// units go first. Each case has a holder and what it takes. Logged in order, with the seconds since the case began:
//   load <who registered>  trig=GetTriggerUnit tran=GetTransportUnit load=GetLoadedUnit, then in=IsUnitInTransport of
//                          the loaded one, its order, and where it is from the holder
//   order                  an order event of one of the players
//   back                   when the native that gave the order returns
// "p0", "p1", "hostile" and "passive" registered the player event for that player, "holder" and "taken" the unit event
// for that unit. A name ends in + for a unit without life, in - for a hidden one and is ? for none.
// Run: tools/oww.py parity load-events --ensure --timeout 160
//
// globals
//     integer lde_case = -1
//     timer lde_clock = null
//     timer lde_step = null
//     group lde_units = null
//     unit lde_a = null
//     unit lde_b = null
//     unit lde_c = null
//     trigger lde_holder = null
//     trigger lde_taken = null
//     real lde_x = 0.0
//     real lde_y = 0.0
// endglobals

function Lde_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(lde_clock), 1, 1) + " " + s)
endfunction

function Lde_Name takes unit u returns string
    local string s
    if u == null then
        return "?"
    endif
    set s = UnitId2String(GetUnitTypeId(u))
    if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 then
        set s = s + "+"
    endif
    if IsUnitHidden(u) then
        set s = s + "-"
    endif
    return s
endfunction

function Lde_Flag takes boolean b returns string
    if b then
        return "yes"
    endif
    return "no"
endfunction

function Lde_Loaded takes string who returns nothing
    local unit u = GetLoadedUnit()
    local unit h = GetTransportUnit()
    local string s = "load " + who + " trig=" + Lde_Name(GetTriggerUnit()) + " tran=" + Lde_Name(h) + " load=" + Lde_Name(u)
    set s = s + " in=" + Lde_Flag(IsUnitInTransport(u, lde_a)) + " loaded=" + Lde_Flag(IsUnitLoaded(u))
    set s = s + " order=" + OrderId2String(GetUnitCurrentOrder(u)) + " holder=" + OrderId2String(GetUnitCurrentOrder(lde_a))
    call Lde_Log(s + " at " + R2SW(GetUnitX(u) - GetUnitX(lde_a), 1, 0) + "," + R2SW(GetUnitY(u) - GetUnitY(lde_a), 1, 0))
    set u = null
    set h = null
endfunction

function Lde_P0 takes nothing returns nothing
    call Lde_Loaded("p0")
endfunction

function Lde_P1 takes nothing returns nothing
    call Lde_Loaded("p1")
endfunction

function Lde_Hostile takes nothing returns nothing
    call Lde_Loaded("hostile")
endfunction

function Lde_Passive takes nothing returns nothing
    call Lde_Loaded("passive")
endfunction

function Lde_Holder takes nothing returns nothing
    call Lde_Loaded("holder")
endfunction

function Lde_Taken takes nothing returns nothing
    call Lde_Loaded("taken")
endfunction

function Lde_Order takes nothing returns nothing
    call Lde_Log("order " + Lde_Name(GetTriggerUnit()) + " " + OrderId2String(GetIssuedOrderId()))
endfunction

function Lde_On takes player p, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_LOADED, null)
    call TriggerAddAction(t, c)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Lde_Order)
    set t = null
endfunction

function Lde_Make takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, lde_x + x, lde_y + y, 270.0)
    call GroupAddUnit(lde_units, u)
    return u
endfunction

function Lde_Title takes integer i returns string
    if i < 5 then
        return SubString("load    smart   allied  alsmart burrow  ", i * 8, i * 8 + 8)
    elseif i < 10 then
        return SubString("battle  wisps   corpse  exhume  devour  ", (i - 5) * 8, (i - 5) * 8 + 8)
    endif
    return SubString("two     kill    ", (i - 10) * 8, (i - 10) * 8 + 8)
endfunction

// The units of a case, two seconds before it begins.
function Lde_Scene takes integer i returns nothing
    set lde_a = null
    set lde_b = null
    set lde_c = null
    if i <= 3 or i >= 10 then
        set lde_a = Lde_Make(Player(0), 'nzep', 0.0, 0.0)
        if i == 2 or i == 3 then
            set lde_b = Lde_Make(Player(1), 'hfoo', 300.0, 0.0)
        else
            set lde_b = Lde_Make(Player(0), 'hfoo', 300.0, 0.0)
        endif
        if i >= 10 then
            set lde_c = Lde_Make(Player(0), 'ogru', 100.0, 100.0)
        endif
    elseif i == 4 or i == 5 then
        set lde_a = Lde_Make(Player(0), 'otrb', 0.0, 0.0)
        set lde_b = Lde_Make(Player(0), 'opeo', 400.0, 0.0)
        set lde_c = Lde_Make(Player(0), 'opeo', 450.0, 100.0)
    elseif i == 6 then
        set lde_c = Lde_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', 0.0, 0.0)
        call SetResourceAmount(lde_c, 5000)
        set lde_a = Lde_Make(Player(0), 'etol', 0.0, 640.0)
        set lde_b = Lde_Make(Player(0), 'ewsp', 400.0, 0.0)
        call IssueTargetOrder(lde_a, "entangleinstant", lde_c)
    elseif i == 7 then
        set lde_b = Lde_Make(Player(0), 'hfoo', 250.0, 0.0)
        call KillUnit(lde_b)
    elseif i == 8 then
        call SetPlayerTechResearched(Player(0), 'Ruex', 1)
    elseif i == 9 then
        set lde_a = Lde_Make(Player(0), 'okod', 0.0, 0.0)
        set lde_b = Lde_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 300.0, 0.0)
        call PauseUnit(lde_b, true)
    endif
endfunction

function Lde_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set lde_a = GetEnumUnit()
        call GroupAddUnit(lde_units, lde_a)
    endif
endfunction

function Lde_Act takes integer i returns real
    local boolean ok = true
    local real seconds = 6.0
    local group g
    if i == 0 or i >= 10 then
        set ok = IssueTargetOrder(lde_a, "load", lde_b)
    elseif i == 1 then
        set ok = IssueTargetOrder(lde_b, "smart", lde_a)
    elseif i == 2 then
        set ok = IssueTargetOrder(lde_a, "load", lde_b)
    elseif i == 3 then
        set ok = IssueTargetOrder(lde_b, "smart", lde_a)
    elseif i == 4 then
        set ok = IssueTargetOrder(lde_b, "smart", lde_a)
    elseif i == 5 then
        set ok = IssueImmediateOrder(lde_a, "battlestations")
    elseif i == 6 then
        set ok = IssueTargetOrder(lde_b, "harvest", lde_a)
        set seconds = 8.0
    elseif i == 7 then
        set lde_a = Lde_Make(Player(0), 'umtw', 0.0, 0.0)
        call TriggerRegisterUnitEvent(lde_holder, lde_a, EVENT_UNIT_LOADED)
        set ok = IssueTargetOrder(lde_a, "loadcorpse", lde_b)
        set seconds = 8.0
    elseif i == 8 then
        set lde_a = Lde_Make(Player(0), 'umtw', 0.0, 0.0)
        set seconds = 18.0
    elseif i == 9 then
        set ok = IssueTargetOrder(lde_a, "devour", lde_b)
        set seconds = 8.0
    endif
    if ok then
        call Lde_Log("back")
    else
        call Lde_Log("back refused")
    endif
    return seconds
endfunction

function Lde_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// Case 10 loads a second unit; case 11's holder dies with its load.
function Lde_Half takes nothing returns nothing
    if lde_case == 10 then
        call Lde_Log("half " + Lde_Name(lde_b))
        call IssueTargetOrder(lde_a, "load", lde_c)
        call Lde_Log("back")
    elseif lde_case == 11 then
        call Lde_Log("half " + Lde_Name(lde_b))
        call KillUnit(lde_a)
        call Lde_Log("back " + Lde_Name(lde_b))
    endif
endfunction

function Lde_Begin takes nothing returns nothing
    local group g = CreateGroup()
    local real seconds
    call TimerStart(lde_clock, 1000.0, false, null)
    call Preload("PROBE case " + I2S(lde_case) + " " + Lde_Title(lde_case))
    if lde_case == 6 then
        call GroupEnumUnitsInRange(g, lde_x, lde_y, 1000.0, null)
        call ForGroup(g, function Lde_FindMine)
    endif
    call DestroyGroup(g)
    set g = null
    set lde_holder = CreateTrigger()
    set lde_taken = CreateTrigger()
    call TriggerAddAction(lde_holder, function Lde_Holder)
    call TriggerAddAction(lde_taken, function Lde_Taken)
    if lde_a != null then
        call TriggerRegisterUnitEvent(lde_holder, lde_a, EVENT_UNIT_LOADED)
    endif
    if lde_b != null then
        call TriggerRegisterUnitEvent(lde_taken, lde_b, EVENT_UNIT_LOADED)
    endif
    call TimerStart(CreateTimer(), 3.0, false, function Lde_Half)
    call TimerStart(lde_step, Lde_Act(lde_case), false, null)
endfunction

function Lde_Next takes nothing returns nothing
    if lde_case >= 0 then
        call Lde_Log("end " + Lde_Name(lde_a) + " " + Lde_Name(lde_b) + " in=" + Lde_Flag(IsUnitInTransport(lde_b, lde_a)))
        call DestroyTrigger(lde_holder)
        call DestroyTrigger(lde_taken)
        call ForGroup(lde_units, function Lde_RemoveOne)
        call GroupClear(lde_units)
        call GroupEnumUnitsInRange(lde_units, lde_x, lde_y, 1500.0, null)
        call ForGroup(lde_units, function Lde_RemoveOne)
        call GroupClear(lde_units)
    endif
    set lde_case = lde_case + 1
    if lde_case > 11 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("loadevents.txt")
        return
    endif
    call Lde_Scene(lde_case)
    if lde_case == 6 or lde_case == 7 then
        call TimerStart(CreateTimer(), 6.0, false, function Lde_Begin)
    else
        call TimerStart(CreateTimer(), 2.0, false, function Lde_Begin)
    endif
endfunction

function Lde_RemoveAll takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Lde_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Lde_Ally takes player a, player b returns nothing
    call SetPlayerAlliance(a, b, ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(a, b, ALLIANCE_HELP_REQUEST, true)
    call SetPlayerAlliance(a, b, ALLIANCE_HELP_RESPONSE, true)
    call SetPlayerAlliance(a, b, ALLIANCE_SHARED_SPELLS, true)
    call SetPlayerAlliance(a, b, ALLIANCE_SHARED_VISION, true)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set lde_clock = CreateTimer()
    set lde_step = CreateTimer()
    set lde_units = CreateGroup()
    set lde_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set lde_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call Lde_RemoveAll()
    call Lde_Ally(Player(0), Player(1))
    call Lde_Ally(Player(1), Player(0))
    call Lde_On(Player(0), function Lde_P0)
    call Lde_On(Player(1), function Lde_P1)
    call Lde_On(Player(PLAYER_NEUTRAL_AGGRESSIVE), function Lde_Hostile)
    call Lde_On(Player(PLAYER_NEUTRAL_PASSIVE), function Lde_Passive)
    call TriggerRegisterTimerExpireEvent(t, lde_step)
    call TriggerAddAction(t, function Lde_Next)
    call Lde_Next()
    set t = null
endfunction
