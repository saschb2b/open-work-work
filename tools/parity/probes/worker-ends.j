// PROBE (#3273, #3274, #3326): when a worker's order ends, and what a worker that goes leaves of its building.
// Each case has a place and a player of its own (cases above 11 share a player's purse with none that pays). Rows: the
// case, then in order the seconds since its order (looked at every 0.02 s) and what changed: oID the worker's order, H1/H0
// hidden or not, $GOLD/LUMBER its player's purse, LLIFE of the building in steps of 50, b a construction begun, c one
// cancelled, B one finished, d a death of the building (D of the worker), F and N the worker's spell finished and ended,
// > what the script did at that moment. "end" rows: the units at the end.
// The first cases repair a Farm of 200 life that a script heals to 500 after 1 s ("hurt" cuts it to 300 again at 2 s).
// The next build and are left alone. The last build and lose the worker 2 s later, removed or killed.
// Run: tools/oww.py parity worker-ends --ensure --timeout 200
//
// globals
//     timer wke_clock = null
//     unit array wke_w
//     unit array wke_b
//     string array wke_name
//     string array wke_log
//     integer array wke_order
//     integer array wke_gold
//     integer array wke_lumber
//     integer array wke_life
//     integer array wke_what
//     boolean array wke_hid
//     integer wke_n = 0
// endglobals

function WKE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function WKE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function WKE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("worker-ends.txt")
endfunction

function WKE_Say takes integer i, string s returns nothing
    set wke_log[i] = wke_log[i] + " " + R2SW(TimerGetElapsed(wke_clock), 1, 2) + s
endfunction

function WKE_Of takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= wke_n
        if u == wke_w[i] or u == wke_b[i] then
            return i
        endif
        set i = i + 1
    endloop
    return 40
endfunction

function WKE_Begun takes nothing returns nothing
    local unit u = GetConstructingStructure()
    local integer i = 0
    loop
        exitwhen i >= wke_n
        if wke_b[i] == null and SquareRoot(Pow(GetUnitX(u) - GetUnitX(wke_w[i]), 2.0) + Pow(GetUnitY(u) - GetUnitY(wke_w[i]), 2.0)) < 450.0 then
            set wke_b[i] = u
            call WKE_Say(i, "b")
            return
        endif
        set i = i + 1
    endloop
endfunction
function WKE_Cancelled takes nothing returns nothing
    call WKE_Say(WKE_Of(GetCancelledStructure()), "c")
endfunction
function WKE_Finished takes nothing returns nothing
    call WKE_Say(WKE_Of(GetConstructedStructure()), "B")
endfunction
function WKE_Died takes nothing returns nothing
    local integer i = WKE_Of(GetTriggerUnit())
    if GetTriggerUnit() == wke_w[i] then
        call WKE_Say(i, "D")
    else
        call WKE_Say(i, "d")
    endif
endfunction
function WKE_F takes nothing returns nothing
    call WKE_Say(WKE_Of(GetTriggerUnit()), "F")
endfunction
function WKE_N takes nothing returns nothing
    call WKE_Say(WKE_Of(GetTriggerUnit()), "N")
endfunction

function WKE_Look takes nothing returns nothing
    local integer i = 0
    local integer k
    local player p
    loop
        exitwhen i >= wke_n
        set k = GetUnitCurrentOrder(wke_w[i])
        if k != wke_order[i] then
            set wke_order[i] = k
            call WKE_Say(i, "o" + I2S(k))
        endif
        if IsUnitHidden(wke_w[i]) != wke_hid[i] then
            set wke_hid[i] = not wke_hid[i]
            if wke_hid[i] then
                call WKE_Say(i, "H1")
            else
                call WKE_Say(i, "H0")
            endif
        endif
        if i < 12 then
            set p = Player(i)
            if GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD) != wke_gold[i] or GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER) != wke_lumber[i] then
                set wke_gold[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)
                set wke_lumber[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)
                call WKE_Say(i, "$" + I2S(wke_gold[i]) + "/" + I2S(wke_lumber[i]))
            endif
        endif
        set k = R2I(GetWidgetLife(wke_b[i])) / 50
        if k != wke_life[i] then
            set wke_life[i] = k
            call WKE_Say(i, "L" + I2S(k * 50))
        endif
        set i = i + 1
    endloop
endfunction

function WKE_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    loop
        exitwhen i >= 12
        call TriggerRegisterPlayerUnitEvent(t, Player(i), what, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, run)
endfunction

function WKE_Case takes string name, integer worker, integer site, integer what returns nothing
    local integer i = wke_n
    local player p = Player(ModuloInteger(i, 12))
    local real x = GetStartLocationX(0) - 1700.0 + 1100.0 * ModuloInteger(i, 4)
    local real y = GetStartLocationY(0) + 500.0 - 700.0 * (i / 4)
    set wke_n = wke_n + 1
    set wke_name[i] = name
    set wke_what[i] = what
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 2000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 2000)
    set wke_gold[i] = 2000
    set wke_lumber[i] = 2000
    set wke_w[i] = CreateUnit(p, worker, x, y, 0.0)
    if what <= 1 then
        set wke_b[i] = CreateUnit(p, site, x + 256.0, y, 270.0)
        call SetWidgetLife(wke_b[i], 200.0)
        set wke_life[i] = 4
        call WKE_Say(i, " back " + WKE_B(IssueTargetOrder(wke_w[i], "repair", wke_b[i])))
    else
        if worker == 'uaco' then
            call SetBlight(p, x + 256.0, y, 512.0, true)
        endif
        call WKE_Say(i, " back " + WKE_B(IssueBuildOrderById(wke_w[i], site, x + 256.0, y)))
    endif
endfunction

function WKE_Heal takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= wke_n
        if wke_what[i] <= 1 then
            call WKE_Say(i, ">heal")
            call SetWidgetLife(wke_b[i], 500.0)
        endif
        set i = i + 1
    endloop
endfunction

function WKE_Go takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= wke_n
        if wke_what[i] == 1 then
            call WKE_Say(i, ">hurt")
            call SetWidgetLife(wke_b[i], 300.0)
        elseif wke_what[i] == 3 then
            call WKE_Say(i, ">remove")
            call RemoveUnit(wke_w[i])
            call WKE_Say(i, "back $" + I2S(GetPlayerState(Player(ModuloInteger(i, 12)), PLAYER_STATE_RESOURCE_GOLD)))
        elseif wke_what[i] == 4 then
            call WKE_Say(i, ">kill")
            call KillUnit(wke_w[i])
            call WKE_Say(i, "back $" + I2S(GetPlayerState(Player(ModuloInteger(i, 12)), PLAYER_STATE_RESOURCE_GOLD)))
        endif
        set i = i + 1
    endloop
endfunction

function WKE_One takes unit u returns string
    if u == null or GetUnitTypeId(u) == 0 then
        return "gone"
    endif
    return UnitId2String(GetUnitTypeId(u)) + ":o" + I2S(GetUnitCurrentOrder(u)) + ":h" + WKE_B(IsUnitHidden(u)) + ":" + R2SW(GetWidgetLife(u), 1, 0)
endfunction

function WKE_Rows takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= wke_n
        call Preload("PROBE " + wke_name[i] + " |" + wke_log[i])
        call Preload("PROBE end " + wke_name[i] + " worker=" + WKE_One(wke_w[i]) + " building=" + WKE_One(wke_b[i]))
        set i = i + 1
    endloop
    call WKE_End()
endfunction

function WKE_Run takes nothing returns nothing
    set wke_clock = CreateTimer()
    call WKE_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_START, function WKE_Begun)
    call WKE_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, function WKE_Cancelled)
    call WKE_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function WKE_Finished)
    call WKE_Hear(EVENT_PLAYER_UNIT_DEATH, function WKE_Died)
    call WKE_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function WKE_F)
    call WKE_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function WKE_N)
    call TimerStart(wke_clock, 200.0, false, null)
    call WKE_Case("peasant heals", 'hpea', 'hhou', 0)
    call WKE_Case("peasant hurt", 'hpea', 'hhou', 1)
    call WKE_Case("peon heals", 'opeo', 'hhou', 0)
    call WKE_Case("acolyte heals", 'uaco', 'hhou', 0)
    call WKE_Case("acolyte builds", 'uaco', 'uzig', 2)
    call WKE_Case("peasant builds", 'hpea', 'hbla', 2)
    call WKE_Case("peon removed", 'opeo', 'otrb', 3)
    call WKE_Case("peon killed", 'opeo', 'otrb', 4)
    call WKE_Case("wisp removed", 'ewsp', 'emow', 3)
    call WKE_Case("wisp killed", 'ewsp', 'emow', 4)
    call WKE_Case("slave removed", 'nmpe', 'nntg', 3)
    call WKE_Case("peasant removed", 'hpea', 'hbla', 3)
    call TimerStart(CreateTimer(), 0.02, true, function WKE_Look)
    call TimerStart(CreateTimer(), 1.0, false, function WKE_Heal)
    call TimerStart(CreateTimer(), 3.0, false, function WKE_Go)
    call TimerStart(CreateTimer(), 30.0, false, function WKE_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function WKE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function WKE_Run)
endfunction
