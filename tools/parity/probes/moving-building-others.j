// #3245: a unit marked as a building (ubdg=1) that has a speed, beside other units, in 1.29.2. Lost Temple's creeps are
// removed first. Seventeen scenes 704 by 512 apart, each with a Footman type marked as a building or a Guard Tower type with
// a speed next to a stock control:
//   idle     stands 450 from a paused Ogre: does it attack by itself
//   attack   gets an Attack order on a paused Ogre 800 away
//   farm     stands where a Peasant of its owner is ordered to build a Farm
//   follow   a Footman gets Smart on it; 1.5 s later it walks 300 on
//   melee    walks 300 and is paused; then an enemy Footman attacks it: how far apart, and what it lost
//   stack    three of the type are made on one point, the third is put on the first by SetUnitPosition after 2 s
// "PROBE <scene> <type> ..." rows: the place and order of the unit and of the one beside it every second.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/moving-building-others.j
// globals
//     unit array mo_u
//     unit array mo_o
//     unit array mo_w
//     string array mo_name
//     string array mo_kind
//     integer mo_n = 0
//     integer mo_tick = 0
// endglobals

function MO_X takes integer n returns real
    return -3584.0 + 704.0 * ModuloInteger(n, 4)
endfunction

function MO_Y takes integer n returns real
    return -3392.0 + 512.0 * (n / 4)
endfunction

function MO_Ten takes real v returns string
    return I2S(10 * R2I((v + 1005.0) / 10.0) - 1000)
endfunction

function MO_Row takes integer n, string s returns nothing
    call Preload("PROBE " + mo_kind[n] + " " + mo_name[n] + " " + s)
endfunction

function MO_At takes integer n, unit u returns string
    return MO_Ten(GetUnitX(u) - MO_X(n)) + "," + MO_Ten(GetUnitY(u) - MO_Y(n)) + " order " + I2S(GetUnitCurrentOrder(u))
endfunction

function MO_Type takes integer id, string name returns nothing
endfunction

function MO_Types takes nothing returns nothing
    call MO_Type('h000', "hfoo.ubdg=1")
    call MO_Type('h001', "hfoo.ubdg=1;umvs=0")
    call MO_Type('h002', "hgtw.umvs=100;umvr=0.3")
    call MO_Type('h003', "hgtw.umvs=100;umvr=0.3;umvt=hover;upat=")
    call MO_Type('h004', "hfoo.ubdg=1;umvt=")
endfunction

function MO_Scene takes string kind, integer id, string name returns nothing
    local player p = Player(0)
    if kind == "melee" then
        set p = Player(1)
    endif
    set mo_u[mo_n] = CreateUnit(p, id, MO_X(mo_n), MO_Y(mo_n), 0.0)
    set mo_kind[mo_n] = kind
    set mo_name[mo_n] = name
    if kind == "idle" or kind == "attack" then
        if kind == "idle" then
            set mo_o[mo_n] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', MO_X(mo_n) + 450.0, MO_Y(mo_n), 180.0)
        else
            call SetUnitAcquireRange(mo_u[mo_n], 0.0)
            set mo_o[mo_n] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', MO_X(mo_n) + 800.0, MO_Y(mo_n), 180.0)
        endif
        call PauseUnit(mo_o[mo_n], true)
    elseif kind == "farm" then
        set mo_o[mo_n] = CreateUnit(p, 'hpea', MO_X(mo_n) - 250.0, MO_Y(mo_n), 0.0)
    elseif kind == "follow" then
        set mo_o[mo_n] = CreateUnit(p, 'hfoo', MO_X(mo_n) - 250.0, MO_Y(mo_n), 0.0)
    elseif kind == "stack" then
        set mo_w[mo_n] = CreateUnit(p, id, MO_X(mo_n), MO_Y(mo_n), 0.0)
        set mo_o[mo_n] = CreateUnit(p, id, MO_X(mo_n), MO_Y(mo_n), 0.0)
        call MO_Row(mo_n, "made " + MO_Ten(GetUnitX(mo_w[mo_n]) - MO_X(mo_n)) + "," + MO_Ten(GetUnitY(mo_w[mo_n]) - MO_Y(mo_n)) + " and " + MO_Ten(GetUnitX(mo_o[mo_n]) - MO_X(mo_n)) + "," + MO_Ten(GetUnitY(mo_o[mo_n]) - MO_Y(mo_n)))
    endif
    set mo_n = mo_n + 1
endfunction

function MO_Farm takes integer n returns nothing
    local group g = CreateGroup()
    local unit f
    call GroupEnumUnitsInRange(g, MO_X(n), MO_Y(n), 200.0, null)
    loop
        set f = FirstOfGroup(g)
        exitwhen f == null or GetUnitTypeId(f) == 'hhou'
        call GroupRemoveUnit(g, f)
    endloop
    call DestroyGroup(g)
    if f == null then
        call MO_Row(n, "no farm")
    else
        call MO_Row(n, "farm at " + MO_Ten(GetUnitX(f) - MO_X(n)) + "," + MO_Ten(GetUnitY(f) - MO_Y(n)))
    endif
endfunction

function MO_Begin takes integer n returns nothing
    if mo_kind[n] == "attack" then
        call MO_Row(n, "takes " + I2S(IntegerTertiaryOp(IssueTargetOrder(mo_u[n], "attack", mo_o[n]), 1, 0)))
    elseif mo_kind[n] == "farm" then
        call MO_Row(n, "takes " + I2S(IntegerTertiaryOp(IssueBuildOrderById(mo_o[n], 'hhou', MO_X(n), MO_Y(n)), 1, 0)))
    elseif mo_kind[n] == "follow" then
        call MO_Row(n, "takes " + I2S(IntegerTertiaryOp(IssueTargetOrder(mo_o[n], "smart", mo_u[n]), 1, 0)))
    elseif mo_kind[n] == "melee" then
        call IssuePointOrder(mo_u[n], "move", MO_X(n) + 300.0, MO_Y(n))
    endif
endfunction

function MO_Tick takes nothing returns nothing
    local integer n = 0
    set mo_tick = mo_tick + 1
    loop
        exitwhen n >= mo_n
        if mo_tick == 5 then
            call MO_Begin(n)
        elseif mo_tick == 20 and mo_kind[n] == "follow" then
            call IssuePointOrder(mo_u[n], "move", MO_X(n) + 300.0, MO_Y(n))
        elseif mo_tick == 20 and mo_kind[n] == "stack" then
            call SetUnitPosition(mo_o[n], MO_X(n), MO_Y(n))
        elseif mo_tick == 45 and mo_kind[n] == "melee" then
            call PauseUnit(mo_u[n], true)
            set mo_o[n] = CreateUnit(Player(0), 'hfoo', MO_X(n) - 150.0, MO_Y(n) - 160.0, 0.0)
            call IssueTargetOrder(mo_o[n], "attack", mo_u[n])
        elseif mo_tick > 5 and ModuloInteger(mo_tick, 10) == 0 then
            call MO_Row(n, "t" + I2S(mo_tick / 10) + " " + MO_At(n, mo_u[n]) + " other " + MO_At(n, mo_o[n]))
            if mo_tick == 80 and mo_kind[n] == "farm" then
                call MO_Farm(n)
            elseif mo_tick == 80 and mo_kind[n] == "melee" then
                call MO_Row(n, "lost life " + I2S(IntegerTertiaryOp(GetUnitState(mo_u[n], UNIT_STATE_LIFE) < GetUnitState(mo_u[n], UNIT_STATE_MAX_LIFE) - 1.0, 1, 0)))
                call MO_Row(n, "apart " + MO_Ten(SquareRoot(Pow(GetUnitX(mo_u[n]) - GetUnitX(mo_o[n]), 2.0) + Pow(GetUnitY(mo_u[n]) - GetUnitY(mo_o[n]), 2.0))))
            endif
        endif
        set n = n + 1
    endloop
    if mo_tick == 80 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("moving-building-others.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MO_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function MO_Remove)
    call DestroyGroup(g)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 2000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 2000)
    call MO_Types()
    call MO_Scene("idle", 'h000', "building")
    call MO_Scene("farm", 'h000', "building")
    call MO_Scene("farm", 'h001', "building-no-speed")
    call MO_Scene("farm", 'hfoo', "stock")
    call MO_Scene("idle", 'hfoo', "stock")
    call MO_Scene("follow", 'h000', "building")
    call MO_Scene("follow", 'hfoo', "stock")
    call MO_Scene("melee", 'hgtw', "stock")
    call MO_Scene("attack", 'h000', "building")
    call MO_Scene("melee", 'h002', "tower-walked")
    call MO_Scene("melee", 'h003', "tower-no-footprint")
    call MO_Scene("attack", 'h002', "tower")
    call MO_Scene("stack", 'h000', "building")
    call MO_Scene("stack", 'h001', "building-no-speed")
    call MO_Scene("stack", 'hfoo', "stock")
    call MO_Scene("stack", 'h003', "tower-no-footprint")
    call MO_Scene("stack", 'h004', "building-no-movement-type")
    call TimerStart(CreateTimer(), 0.1, true, function MO_Tick)
endfunction
