// AImove for a group (#2139): does GroupPointOrderById(g, 851988) keep a script's group in formation as "move" does, or
// does each unit walk to the point by itself? 12 Footmen of Player 1 (3 deep, 4 wide, 72 apart) and a Knight, whose
// own speed is 350 against their 270, on Lost Temple's open lane from (-3400, -2880) to (-1600, -2880): scene 1 by
// AImove, scene 2 by "move", scene 3 by AImove one unit at a time. Lines: "<scene> P <t in 0.1 s> <i> <x> <y>
// <current order>" 2 s and 10 s after the order, i 12 the Knight, and "<scene> E <i> <order id> <x> <y>" for every
// issued point order. A formation ends 4c + 64 apart and the Knight walks at the Footmen's speed; single walkers pack
// round the point. `python3 tools/oww.py parity aimove-group --ensure` splices it into (4)LostTemple.w3m.
// globals
// unit array walk_units
// group walk_group = null
// integer walk_scene = 0
// timer walk_clock = null
// endglobals

function Walk_Issued takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 12
        if walk_units[i] == GetTriggerUnit() then
            call Preload("PROBE " + I2S(walk_scene) + " E " + I2S(i) + " " + I2S(GetIssuedOrderId()) + " " + I2S(R2I(GetOrderPointX())) + " " + I2S(R2I(GetOrderPointY())))
        endif
        set i = i + 1
    endloop
endfunction

function Walk_Log takes integer t returns nothing
    local integer i = 0
    loop
        exitwhen i > 12
        call Preload("PROBE " + I2S(walk_scene) + " P " + I2S(t) + " " + I2S(i) + " " + I2S(R2I(GetUnitX(walk_units[i]))) + " " + I2S(R2I(GetUnitY(walk_units[i]))) + " " + I2S(GetUnitCurrentOrder(walk_units[i])))
        set i = i + 1
    endloop
endfunction

function Walk_Make takes nothing returns nothing
    local integer i = 0
    call GroupClear(walk_group)
    loop
        exitwhen i >= 12
        set walk_units[i] = CreateUnit(Player(0), 'hfoo', -3400.0 + (i / 4 - 1) * 72.0, -2880.0 + (ModuloInteger(i, 4) - 1.5) * 72.0, 0.0)
        call GroupAddUnit(walk_group, walk_units[i])
        set i = i + 1
    endloop
    set walk_units[12] = CreateUnit(Player(0), 'hkni', -3400.0 - 180.0, -2880.0, 0.0)
    call GroupAddUnit(walk_group, walk_units[12])
endfunction

function Walk_End takes nothing returns nothing
    local integer i = 0
    call Walk_Log(100)
    loop
        exitwhen i > 12
        call RemoveUnit(walk_units[i])
        set i = i + 1
    endloop
    if walk_scene == 3 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("aimove-group.txt")
    else
        call ExecuteFunc("Walk_Begin")
    endif
endfunction

function Walk_Half takes nothing returns nothing
    call Walk_Log(20)
    call TimerStart(walk_clock, 8.0, false, function Walk_End)
endfunction

function Walk_Order takes nothing returns nothing
    local integer i = 0
    if walk_scene == 1 then
        call GroupPointOrderById(walk_group, 851988, -1600.0, -2880.0)
    elseif walk_scene == 2 then
        call GroupPointOrder(walk_group, "move", -1600.0, -2880.0)
    else
        loop
            exitwhen i > 12
            call IssuePointOrderById(walk_units[i], 851988, -1600.0, -2880.0)
            set i = i + 1
        endloop
    endif
    call TimerStart(walk_clock, 2.0, false, function Walk_Half)
endfunction

function Walk_Begin takes nothing returns nothing
    set walk_scene = walk_scene + 1
    call Walk_Make()
    call TimerStart(walk_clock, 1.0, false, function Walk_Order)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    set walk_group = CreateGroup()
    set walk_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Walk_Issued)
    call Walk_Begin()
endfunction
