// #3004: when an order at a building is over. Lost Temple's centre creeps are removed first; each Player 0 Footman stands
// 600 south of its building and gets its target order at 0.5 s: 1 move and 2 smart at an own Farm, 3 move and 4 smart
// at an own Barracks, 5 move at a Player 1 Farm, 6 move and 7 smart at a neutral Goblin Merchant, 8 move at an own
// Footman, 9 a Footman beside the Farm, smart. "PROBE order <n> <answer>" and from 0.75 s to 6 s every 0.25 s
// "PROBE t=<ms> <n>=<current order>/<distance> ...".
// globals
//     unit array fb_unit
//     unit array fb_goal
//     integer fb_ms = 0
// endglobals

function Fb_Distance takes integer n returns string
    local real dx = GetUnitX(fb_unit[n]) - GetUnitX(fb_goal[n])
    local real dy = GetUnitY(fb_unit[n]) - GetUnitY(fb_goal[n])
    return I2S(R2I(SquareRoot(dx * dx + dy * dy) + 0.5))
endfunction

function Fb_Tick takes nothing returns nothing
    local integer n = 1
    local string row = ""
    local string order
    set fb_ms = fb_ms + 250
    loop
        exitwhen n > 9
        if fb_ms == 500 then
            set order = "move"
            if n == 2 or n == 4 or n == 7 or n == 9 then
                set order = "smart"
            endif
            if IssueTargetOrder(fb_unit[n], order, fb_goal[n]) then
                call Preload("PROBE order " + I2S(n) + " " + order + " 1")
            else
                call Preload("PROBE order " + I2S(n) + " " + order + " 0")
            endif
        endif
        set row = row + " " + I2S(n) + "=" + I2S(GetUnitCurrentOrder(fb_unit[n])) + "/" + Fb_Distance(n)
        set n = n + 1
    endloop
    if fb_ms > 500 then
        call Preload("PROBE t=" + I2S(fb_ms) + row)
    endif
    if fb_ms >= 6000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-building.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Fb_Make takes integer n, integer id, player owner, real away returns nothing
    local real x = -2000.0 + 400.0 * I2R(n)
    set fb_goal[n] = CreateUnit(owner, id, x, 300.0, 270.0)
    set fb_unit[n] = CreateUnit(Player(0), 'hfoo', x, 300.0 - away, 90.0)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2800.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call Fb_Make(1, 'hhou', Player(0), 600.0)
    call Fb_Make(2, 'hhou', Player(0), 600.0)
    call Fb_Make(3, 'hbar', Player(0), 600.0)
    call Fb_Make(4, 'hbar', Player(0), 600.0)
    call Fb_Make(5, 'hhou', Player(1), 600.0)
    call Fb_Make(6, 'ngme', Player(PLAYER_NEUTRAL_PASSIVE), 600.0)
    call Fb_Make(7, 'ngme', Player(PLAYER_NEUTRAL_PASSIVE), 600.0)
    call Fb_Make(8, 'hfoo', Player(0), 600.0)
    call Fb_Make(9, 'hhou', Player(0), 130.0)
    call TimerStart(CreateTimer(), 0.25, true, function Fb_Tick)
endfunction
