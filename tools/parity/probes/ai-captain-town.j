// Where an attack captain's home is when no script sets one (#2139): the point CaptainGoHome sends a Footman to, by the
// town hall that stands when CreateCaptains runs. The other player's start with its Gold Mine on the other side, a hall
// farther from its mine, a Tree of Life and a Great Hall. ai-captain-homeless.j has the game without a hall.
// Run with: python3 tools/oww.py parity ai-captain-town --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-town.ai=tools/parity/probes/ai-captain-town.ai
// globals
//     integer cw_scene = 0
//     integer cw_step = 0
//     unit cw_unit = null
//     real cw_x = 0.0
//     real cw_y = 0.0
// endglobals

function CW_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

function CW_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cw_scene) + " " + s)
endfunction

function CW_At takes real x, real y returns string
    return I2S(R2I(x - cw_x)) + "," + I2S(R2I(y - cw_y))
endfunction

function CW_Order takes nothing returns nothing
    if GetTriggerUnit() == cw_unit and GetOrderTarget() != null then
        call CW_Row(OrderId2String(GetIssuedOrderId()) + " to the widget at " + CW_At(GetWidgetX(GetOrderTarget()), GetWidgetY(GetOrderTarget())))
    endif
endfunction

function CW_Point takes nothing returns nothing
    if GetTriggerUnit() == cw_unit then
        call CW_Row(OrderId2String(GetIssuedOrderId()) + " to " + CW_At(GetOrderPointX(), GetOrderPointY()))
    endif
endfunction

function CW_Mine takes nothing returns nothing
    call CW_Row("Gold Mine at " + CW_At(GetUnitX(GetEnumUnit()), GetUnitY(GetEnumUnit())))
endfunction

function CW_IsMine takes nothing returns boolean
    return GetUnitTypeId(GetFilterUnit()) == 'ngol'
endfunction

function CW_Hall takes integer id, real x, real y returns nothing
    local unit u
    local group g = CreateGroup()
    set cw_x = x
    set cw_y = y
    set u = CreateUnit(Player(1), id, x, y, 270.0)
    call CW_Row(GetUnitName(u) + " at " + I2S(R2I(GetUnitX(u))) + "," + I2S(R2I(GetUnitY(u))))
    set cw_x = GetUnitX(u)
    set cw_y = GetUnitY(u)
    call GroupEnumUnitsInRange(g, x, y, 1500.0, Condition(function CW_IsMine))
    call ForGroup(g, function CW_Mine)
    call DestroyGroup(g)
endfunction

function CW_Make takes nothing returns nothing
    local location s = GetStartLocationLoc(GetPlayerStartLocation(Player(1)))
    local location o = GetStartLocationLoc(GetPlayerStartLocation(Player(0)))
    if cw_scene == 1 then
        call CW_Hall('htow', GetLocationX(o), GetLocationY(o))
    elseif cw_scene == 2 then
        call CW_Hall('htow', GetLocationX(s), GetLocationY(s) - 384.0)
    elseif cw_scene == 3 then
        call CW_Hall('etol', GetLocationX(s) + 64.0, GetLocationY(s) + 128.0)
    elseif cw_scene == 4 then
        call CW_Hall('ogre', GetLocationX(s), GetLocationY(s))
    endif
    set cw_unit = CreateUnit(Player(1), 'hfoo', GetLocationX(s) - 1100.0, GetLocationY(s) + 330.0, 180.0)
    call RemoveLocation(s)
    call RemoveLocation(o)
endfunction

// Half seconds since the scene began.
function CW_Step takes nothing returns nothing
    local integer t = cw_step
    set cw_step = cw_step + 1
    if t == 0 then
        set cw_scene = cw_scene + 1
        if cw_scene > 4 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-town.txt")
            return
        endif
        call CW_Make()
    elseif t == 1 then
        call CommandAI(Player(1), 1, 0)
    elseif t == 5 then
        call CommandAI(Player(1), 2, 0)
    elseif t == 13 then
        call CommandAI(Player(1), 3, 0)
    elseif t == 15 then
        call CW_Clear(Player(1))
    elseif t == 17 then
        set cw_step = 0
    endif
endfunction

function CW_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.5, true, function CW_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call CW_Clear(Player(0))
    call CW_Clear(Player(1))
    call CW_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CW_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CW_Point)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-town.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CW_First)
endfunction
