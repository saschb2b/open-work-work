// PROBE (#3338): an Entangled Gold Mine whose gold a script takes: with two Wisps at work, and before a Wisp is sent into it
// ("smart" and "harvest"). Rows: the case, what the order answered, then for each second a word when it changed: second,
// gold, "x" dead, "i" with the number of Wisps inside, then each Wisp's order.
// Run: tools/oww.py parity mine-wisp-empty --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     unit array mwe_own
//     string array mwe_name
//     string array mwe_log
//     string array mwe_old
//     unit array mwe_wisp
//     real array mwe_cx
//     real array mwe_cy
//     integer mwe_n = 0
//     integer mwe_at = 0
//     integer mwe_tick = 0
//     string mwe_now = ""
// endglobals

function MWE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MWE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MWE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("mine-wisp-empty.txt")
endfunction

function MWE_Find takes nothing returns boolean
    if GetUnitTypeId(GetFilterUnit()) == 'egol' and GetWidgetLife(GetFilterUnit()) > 0.405 then
        set mwe_own[mwe_at] = GetFilterUnit()
    endif
    return false
endfunction

function MWE_Case takes string name, real x, real y returns nothing
    local unit tree
    local unit mine
    set mwe_n = mwe_n + 1
    set mwe_name[mwe_n] = name
    set mwe_log[mwe_n] = ""
    set mwe_old[mwe_n] = ""
    set mine = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x, y, 270.0)
    call SetResourceAmount(mine, 5000)
    set mwe_cx[mwe_n] = GetUnitX(mine)
    set mwe_cy[mwe_n] = GetUnitY(mine)
    set tree = CreateUnit(Player(1), 'etol', x, y - 600.0, 270.0)
    call IssueTargetOrder(tree, "entangleinstant", mine)
    set tree = null
    set mine = null
endfunction

function MWE_Send takes integer at, integer k, string order returns nothing
    local unit u = CreateUnit(Player(1), 'ewsp', mwe_cx[at] - 300.0, mwe_cy[at] + 100.0 * k, 0.0)
    set mwe_wisp[at * 4 + k] = u
    set mwe_log[at] = mwe_log[at] + " " + order + " " + MWE_B(IssueTargetOrder(u, order, mwe_own[at])) + ";"
    set u = null
endfunction

function MWE_Look takes nothing returns nothing
    local group g
    local integer k
    local integer in
    set mwe_tick = mwe_tick + 1
    if mwe_tick == 10 then
        set g = CreateGroup()
        set mwe_at = 1
        loop
            exitwhen mwe_at > mwe_n
            call GroupEnumUnitsInRange(g, mwe_cx[mwe_at], mwe_cy[mwe_at], 200.0, Condition(function MWE_Find))
            set mwe_at = mwe_at + 1
        endloop
        call DestroyGroup(g)
        set g = null
        call MWE_Send(1, 0, "smart")
        call MWE_Send(1, 1, "smart")
        call SetResourceAmount(mwe_own[2], 0)
        call SetResourceAmount(mwe_own[3], 0)
        call MWE_Send(2, 0, "smart")
        call MWE_Send(3, 0, "harvest")
        call MWE_Send(4, 0, "smart")
    endif
    if mwe_tick == 20 then
        call SetResourceAmount(mwe_own[1], 0)
    endif
    if mwe_tick == 22 then
        call SetResourceAmount(mwe_own[4], 0)
    endif
    if mwe_tick == 45 then
        call SetResourceAmount(mwe_own[2], 100)
    endif
    set mwe_at = 1
    loop
        exitwhen mwe_at > mwe_n
        set mwe_now = " " + I2S(GetResourceAmount(mwe_own[mwe_at]))
        if GetWidgetLife(mwe_own[mwe_at]) < 0.41 then
            set mwe_now = mwe_now + "x"
        endif
        set in = 0
        set k = 0
        loop
            exitwhen k > 1
            if mwe_wisp[mwe_at * 4 + k] != null then
                if IsUnitHidden(mwe_wisp[mwe_at * 4 + k]) or IsUnitInTransport(mwe_wisp[mwe_at * 4 + k], mwe_own[mwe_at]) then
                    set in = in + 1
                endif
                set mwe_now = mwe_now + " o" + I2S(GetUnitCurrentOrder(mwe_wisp[mwe_at * 4 + k]))
            endif
            set k = k + 1
        endloop
        set mwe_now = mwe_now + " i" + I2S(in)
        if mwe_now != mwe_old[mwe_at] then
            set mwe_old[mwe_at] = mwe_now
            set mwe_log[mwe_at] = mwe_log[mwe_at] + " " + I2S(mwe_tick) + "s" + mwe_now + ";"
        endif
        set mwe_at = mwe_at + 1
    endloop
    if mwe_tick == 60 then
        set mwe_at = 1
        loop
            exitwhen mwe_at > mwe_n
            call Preload("PROBE " + mwe_name[mwe_at] + SubString(mwe_log[mwe_at], 0, 200))
            call Preload("PROBE more " + I2S(mwe_at) + SubString(mwe_log[mwe_at], 200, 400))
            set mwe_at = mwe_at + 1
        endloop
        call MWE_End()
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MWE_Run takes nothing returns nothing
    call MWE_Case("two at work", -1984.0, 1472.0)
    call MWE_Case("smart at 0", -384.0, 1472.0)
    call MWE_Case("harvest at 0", 1216.0, 1472.0)
    call MWE_Case("one at work", 2496.0, 1472.0)
    call TimerStart(CreateTimer(), 1.0, true, function MWE_Look)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MWE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MWE_Run)
endfunction
