// PROBE (#3214 #3338): whose gold Acolytes and Wisps take: a Haunted Gold Mine on open ground, one an Acolyte builds on a
// Gold Mine of 5000, one from CreateBlightedGoldmine on a mine of 4000 and an entangled mine of 5000. Each belongs to a
// player of its own. Rows: the case, then every 5 s the covered mine's gold, the mine's own and what the player earned.
// Run: tools/oww.py parity mine-own-gold --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     timer mog_clock = null
//     unit array mog_under
//     unit array mog_own
//     string array mog_name
//     string array mog_log
//     integer array mog_purse
//     real array mog_cx
//     real array mog_cy
//     integer mog_n = 0
//     integer mog_tick = 0
// endglobals

function MOG_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MOG_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MOG_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("mine-own-gold.txt")
endfunction

function MOG_Case takes string name, real x, real y, integer gold returns nothing
    set mog_n = mog_n + 1
    set mog_name[mog_n] = name
    set mog_cx[mog_n] = x
    set mog_cy[mog_n] = y
    set mog_log[mog_n] = ""
    if gold > 0 then
        set mog_under[mog_n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x, y, 270.0)
        call SetResourceAmount(mog_under[mog_n], gold)
    endif
    call SetPlayerState(Player(mog_n), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(mog_n), PLAYER_STATE_RESOURCE_LUMBER, 1000)
endfunction

function MOG_Workers takes integer i, integer id, integer how returns nothing
    local integer k = 0
    loop
        exitwhen k == how
        call IssueImmediateOrderById(CreateUnit(Player(i), id, mog_cx[i] - 300.0, mog_cy[i] - 100.0 + 100.0 * k, 0.0), 852021)
        set k = k + 1
    endloop
endfunction

function MOG_Find takes nothing returns boolean
    local integer i = GetPlayerId(GetOwningPlayer(GetFilterUnit()))
    local integer id = GetUnitTypeId(GetFilterUnit())
    if (id == 'ugol' or id == 'egol') and i <= mog_n and mog_own[i] == null then
        set mog_own[i] = GetFilterUnit()
        set mog_log[i] = mog_log[i] + " own at " + R2SW(TimerGetElapsed(mog_clock), 1, 1)
        if id == 'ugol' then
            call MOG_Workers(i, 'uaco', 2)
        else
            call MOG_Workers(i, 'ewsp', 2)
        endif
        set mog_purse[i] = GetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD)
    endif
    return false
endfunction

function MOG_Built takes nothing returns nothing
    call MOG_Find()
endfunction

function MOG_Look takes nothing returns nothing
    local integer i = 1
    local group g = CreateGroup()
    set mog_tick = mog_tick + 1
    call GroupEnumUnitsInRect(g, GetWorldBounds(), Condition(function MOG_Find))
    call DestroyGroup(g)
    set g = null
    if mog_tick == 25 then
        call SetResourceAmount(mog_own[2], 40)
        call SetResourceAmount(mog_under[3], 30)
        call SetResourceAmount(mog_under[4], 20)
    endif
    if ModuloInteger(mog_tick, 5) == 0 then
        loop
            exitwhen i > mog_n
            set mog_log[i] = mog_log[i] + " " + I2S(mog_tick) + "s " + I2S(GetResourceAmount(mog_under[i])) + "/" + I2S(GetResourceAmount(mog_own[i])) + "/" + I2S(GetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD) - mog_purse[i])
            if GetWidgetLife(mog_own[i]) < 0.41 then
                set mog_log[i] = mog_log[i] + "x"
            endif
            set i = i + 1
        endloop
    endif
    if mog_tick == 50 then
        call KillUnit(mog_own[1])
        call KillUnit(mog_own[2])
        call KillUnit(mog_own[3])
        call KillUnit(mog_own[4])
    endif
    if mog_tick == 60 then
        set i = 1
        loop
            exitwhen i > mog_n
            call Preload("PROBE " + mog_name[i] + " |" + SubString(mog_log[i], 0, 220))
            set i = i + 1
        endloop
        call MOG_End()
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MOG_Run takes nothing returns nothing
    local unit u
    set mog_clock = CreateTimer()
    call TimerStart(mog_clock, 200.0, false, null)
    call MOG_Case("open", -1800.0, 1300.0, 0)
    set u = CreateUnit(Player(1), 'ugol', mog_cx[1], mog_cy[1], 270.0)
    call Preload("PROBE made on open ground: " + I2S(GetResourceAmount(u)))
    call SetResourceAmount(u, 5000)
    call MOG_Case("built", 0.0, 1300.0, 5000)
    call SetBlight(Player(2), mog_cx[2], mog_cy[2], 700.0, true)
    set u = CreateUnit(Player(2), 'uaco', mog_cx[2] - 300.0, mog_cy[2], 0.0)
    call Preload("PROBE build order " + MOG_B(IssueBuildOrderById(u, 'ugol', mog_cx[2], mog_cy[2])) + " " + MOG_B(IssueTargetOrderById(u, 'ugol', mog_under[2])))
    call MOG_Case("blighted", 1800.0, 1300.0, 4000)
    set u = CreateBlightedGoldmine(Player(3), mog_cx[3], mog_cy[3], 270.0)
    call Preload("PROBE blighted " + I2S(GetResourceAmount(u)) + " under " + I2S(GetResourceAmount(mog_under[3])))
    call MOG_Case("entangled", -1800.0, -900.0, 5000)
    set u = CreateUnit(Player(4), 'etol', mog_cx[4], mog_cy[4] + 640.0, 270.0)
    call Preload("PROBE entangle " + MOG_B(IssueTargetOrder(u, "entangleinstant", mog_under[4])))
    call TimerStart(CreateTimer(), 1.0, true, function MOG_Look)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MOG_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MOG_Run)
endfunction
