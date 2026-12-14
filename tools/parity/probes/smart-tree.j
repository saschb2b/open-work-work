//===========================================================================
// PROBE (issue #1973): what a unit that cannot gather does with a Smart order on a tree. Lost Temple, a Summer Tree
// Wall ('LTlt') is made at Player 1's start location; then, one at a time, a unit of Player 1 is made at an offset from
// the tree, facing it, and given IssueTargetOrder(u, "smart", tree). Its order and place are sampled every 0.05 s
// until the order has been 0 for 0.5 s (or 6 s pass). Rows: "s <type> <ox> <oy> ok=<0|1> ord=<order>" right after the
// order; "e <type> <ox> <oy> <t> <x> <y> <d>" with t the seconds until its order became 0, x y its offset from the
// tree then and d that offset's length; "n <type> <ox> <oy> <x> <y> ord=<order>" when it still had an order at 6 s.
// Run: tools/oww.py parity tools/parity/probes/smart-tree.j --record
//
// globals
//         destructable st_tree = null
//         unit st_unit = null
//         integer st_scene = 0
//         integer st_count = 0
//         integer st_ticks = 0
//         integer st_idle = 0
//         real st_t = 0.0
//         real st_x = 0.0
//         real st_y = 0.0
//         integer array st_type
//         real array st_ox
//         real array st_oy
// endglobals
//===========================================================================
function St_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function St_Head takes nothing returns string
    return UnitId2String(st_type[st_scene]) + " " + I2S(R2I(st_ox[st_scene])) + " " + I2S(R2I(st_oy[st_scene]))
endfunction

function St_Next takes nothing returns nothing
    local real ox
    local real oy
    local boolean ok
    if st_scene >= st_count then
        call PauseTimer(GetExpiredTimer())
        call St_Log("done S end")
        call PreloadGenEnd("smarttree1973.txt")
        return
    endif
    set ox = st_ox[st_scene]
    set oy = st_oy[st_scene]
    set st_unit = CreateUnit(Player(1), st_type[st_scene], GetDestructableX(st_tree) + ox, GetDestructableY(st_tree) + oy, Atan2(-oy, -ox) * bj_RADTODEG)
    set ok = IssueTargetOrder(st_unit, "smart", st_tree)
    call St_Log("s " + St_Head() + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " ord=" + OrderId2String(GetUnitCurrentOrder(st_unit)))
    set st_ticks = 0
    set st_idle = 0
endfunction

function St_Tick takes nothing returns nothing
    local real x
    local real y
    if st_unit == null then
        call St_Next()
        return
    endif
    set st_ticks = st_ticks + 1
    set x = GetUnitX(st_unit) - GetDestructableX(st_tree)
    set y = GetUnitY(st_unit) - GetDestructableY(st_tree)
    if GetUnitCurrentOrder(st_unit) == 0 then
        if st_idle == 0 then
            set st_t = st_ticks * 0.05
            set st_x = x
            set st_y = y
        endif
        set st_idle = st_idle + 1
        if st_idle < 10 then
            return
        endif
        call St_Log("e " + St_Head() + " " + R2SW(st_t, 1, 2) + " " + I2S(R2I(st_x)) + " " + I2S(R2I(st_y)) + " " + I2S(R2I(SquareRoot(st_x * st_x + st_y * st_y))))
    elseif st_ticks >= 120 then
        call St_Log("n " + St_Head() + " " + I2S(R2I(x)) + " " + I2S(R2I(y)) + " ord=" + OrderId2String(GetUnitCurrentOrder(st_unit)))
    else
        set st_idle = 0
        return
    endif
    call RemoveUnit(st_unit)
    set st_unit = null
    set st_scene = st_scene + 1
endfunction

function St_Scene takes integer id, real ox, real oy returns nothing
    set st_type[st_count] = id
    set st_ox[st_count] = ox
    set st_oy[st_count] = oy
    set st_count = st_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set g = null
    set st_tree = CreateDestructable('LTlt', GetStartLocationX(1), GetStartLocationY(1), 270.0, 1.0, 0)
    call St_Log("t " + I2S(R2I(GetDestructableX(st_tree))) + " " + I2S(R2I(GetDestructableY(st_tree))))
    call St_Scene('hfoo', -400.0, 0.0)
    call St_Scene('hfoo', 0.0, -400.0)
    call St_Scene('hfoo', 300.0, 300.0)
    call St_Scene('hfoo', -100.0, 0.0)
    call St_Scene('hfoo', -60.0, 0.0)
    call St_Scene('Hpal', -400.0, 0.0)
    call St_Scene('hkni', -400.0, 0.0)
    call St_Scene('hrif', -400.0, 0.0)
    call St_Scene('ogru', 0.0, 400.0)
    call TimerStart(CreateTimer(), 0.05, true, function St_Tick)
endfunction
