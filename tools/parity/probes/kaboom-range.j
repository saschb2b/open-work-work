//===========================================================================
// PROBE (issue #2915): where a Goblin Sapper stands when Kaboom! goes off. One case each 1200 of height, the target
// `gap` east of the Sapper; the order (or the autocast) at 1.0 s. A row logs the blast's time and the distance left.
//===========================================================================
globals
    unit array bomb
    unit array aim
    destructable array wood
    string array what
    integer array kind
    boolean array done
    integer count = 0
    real clock = 0.0
    boolean sent = false
endglobals

function Put takes integer id, player p, real x, real y returns unit
    local unit u = CreateUnit(p, id, x, y, 270.0)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call UnitRemoveAbility(u, 'Aatk')
    return u
endfunction

function X takes nothing returns real
    return -2700.0 + 1800.0 * I2R(count - (count / 4) * 4)
endfunction

function Y takes nothing returns real
    return 2400.0 - 900.0 * I2R(count / 4)
endfunction

// kind: 0 an order at a unit, 1 an order at a destructable, 2 the autocast, 3 an order at a point
function Case takes string name, integer k, integer id, player p, real gap returns nothing
    set what[count] = name
    set kind[count] = k
    set bomb[count] = Put('ngsp', Player(0), X(), Y())
    if k == 1 then
        set wood[count] = CreateDestructable(id, X() + gap, Y(), 270.0, 1.0, 0)
    elseif k != 3 then
        set aim[count] = Put(id, p, X() + gap, Y())
        call SetUnitMoveSpeed(aim[count], 0.0)
    endif
    set count = count + 1
endfunction

function Gap takes integer i returns real
    local real x
    local real y
    if kind[i] == 1 then
        set x = GetWidgetX(wood[i])
        set y = GetWidgetY(wood[i])
    elseif kind[i] == 3 then
        return 0.0
    else
        set x = GetUnitX(aim[i])
        set y = GetUnitY(aim[i])
    endif
    return SquareRoot((x - GetUnitX(bomb[i])) * (x - GetUnitX(bomb[i])) + (y - GetUnitY(bomb[i])) * (y - GetUnitY(bomb[i])))
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    set clock = clock + 0.05
    if clock >= 1.0 and not sent then
        set sent = true
        loop
            exitwhen i >= count
            call Preload("PR start " + what[i] + " gap " + R2S(Gap(i)) + " x " + R2S(GetUnitX(bomb[i])))
            if kind[i] == 0 then
                call IssueTargetOrder(bomb[i], "selfdestruct", aim[i])
            elseif kind[i] == 1 then
                call IssueTargetOrder(bomb[i], "selfdestruct", wood[i])
            elseif kind[i] == 2 then
                call IssueImmediateOrder(bomb[i], "selfdestructon")
            else
                call IssuePointOrder(bomb[i], "selfdestruct", GetUnitX(bomb[i]) + 300.0, GetUnitY(bomb[i]))
            endif
            set i = i + 1
        endloop
    endif
    set i = 0
    loop
        exitwhen i >= count
        if not done[i] and GetWidgetLife(bomb[i]) < 0.5 then
            set done[i] = true
            call Preload("PR blast " + what[i] + " at " + R2S(clock) + " gap " + R2S(Gap(i)) + " x " + R2S(GetUnitX(bomb[i])))
        endif
        set i = i + 1
    endloop
    if clock >= 6.0 then
        set i = 0
        loop
            exitwhen i >= count
            if not done[i] then
                call Preload("PR alive " + what[i] + " gap " + R2S(Gap(i)) + " x " + R2S(GetUnitX(bomb[i])))
            endif
            set i = i + 1
        endloop
        call PreloadGenEnd("kaboom-range.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call Case("Grunt", 0, 'ogru', Player(1), 400.0)
    call Case("own Grunt", 0, 'ogru', Player(0), 400.0)
    call Case("Ward", 0, 'ohwd', Player(1), 400.0)
    call Case("Farm", 0, 'hhou', Player(1), 400.0)
    call Case("Town Hall", 0, 'htow', Player(1), 600.0)
    call Case("Gryphon", 0, 'hgry', Player(1), 400.0)
    call Case("tree", 1, 'LTlt', null, 384.0)
    call Case("crates", 1, 'LTcr', null, 384.0)
    call Case("point", 3, 0, null, 0.0)
    call Case("autocast Grunt 200", 2, 'ogru', Player(1), 200.0)
    call Case("autocast Grunt 400", 2, 'ogru', Player(1), 400.0)
    call Case("autocast Grunt 600", 2, 'ogru', Player(1), 600.0)
    call Case("autocast Farm 200", 2, 'hhou', Player(1), 200.0)
    call Case("autocast Farm 400", 2, 'hhou', Player(1), 400.0)
    call Case("autocast Ward 200", 2, 'ohwd', Player(1), 200.0)
    call Case("autocast Hero 400", 2, 'Hpal', Player(1), 400.0)
    call Case("autocast Grunt 130", 2, 'ogru', Player(1), 130.0)
    call Case("autocast Town Hall 600", 2, 'htow', Player(1), 600.0)
    call TimerStart(CreateTimer(), 0.05, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(3)
    call SetTeams(3)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 0.0, 0.0)
    call DefineStartLocation(2, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(1), RACE_PREF_ORC)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerStartLocation(Player(2), 2)
    call SetPlayerColor(Player(2), ConvertPlayerColor(2))
    call SetPlayerRacePreference(Player(2), RACE_PREF_ORC)
    call SetPlayerController(Player(2), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(2), 2)
    call InitGenericPlayerSlots()
endfunction
