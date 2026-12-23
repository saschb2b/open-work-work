// What a computer's units at home do when another one joins them later, and with a campaign script about whoever attacks
// the town (#3391). ai-home-army.j has the rest. Points are relative to the computer's start location: its Town Hall stands
// there, and the home of the defence captain is (256,288). Three Footmen are made there 1 s into the scene. The enemy is a
// paused Footman who comes 6 s into the scene, and his hits at the Town Hall are scripted, 20 damage each.
//   1, 2      no enemy; a fourth Footman is made 8 s into the scene, 600 and 1500 south of the home
//   3 to 5    SetCampaignAI, 1500 west: one hit; one hit and he is removed 3 s later; six hits, one each second
//   6, 7      SetMeleeAI, one hit and he is removed 3 s later: 1500 west; 2560 west
//   8         SetMeleeAI, 1500 west: one hit, and a fourth Footman is made 700 south of the home in that instant
// Rows, each second and at a change: the script's answers and where the units are (after a unit A AImove, a attack, m
// move, + another order, nothing for none), every order a unit gets, whom it acquires, and the hits.
// Run with: python3 tools/oww.py parity ai-home-late --timeout 900 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-home-late.ai=tools/parity/probes/ai-home-late.ai
// globals
//     integer hl_scene = 1
//     integer hl_step = 0
//     integer hl_last = -1
//     integer hl_polls = 0
//     integer hl_hits = 0
//     unit array hl_unit
//     unit hl_foe = null
//     unit hl_hall = null
//     timer hl_clock = null
//     real hl_from = 0.0
//     real hl_x = 0.0
//     real hl_y = 0.0
//     boolean hl_on = false
// endglobals

function HL_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if u != hl_hall then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function HL_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - hl_x)) + "," + I2S(R2I(GetWidgetY(w) - hl_y))
endfunction

function HL_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(hl_scene) + " " + R2SW(TimerGetElapsed(hl_clock) - hl_from, 1, 1) + " " + s)
endfunction

function HL_Doing takes unit u returns string
    local integer id = GetUnitCurrentOrder(u)
    if id == 0 then
        return ""
    elseif id == 851988 then
        return "A"
    elseif id == 851983 then
        return "a"
    elseif id == 851986 then
        return "m"
    endif
    return "+"
endfunction

function HL_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 4
        if hl_unit[i] != null then
            set s = s + " " + HL_At(hl_unit[i]) + HL_Doing(hl_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function HL_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = ""
    if not hl_on then
        return
    endif
    set hl_polls = hl_polls + 1
    if n == hl_last and ModuloInteger(hl_polls, 10) != 0 then
        return
    endif
    set hl_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = s + " defence-combat"
    endif
    if n / 2 == 1 then
        set s = s + " threatened"
    endif
    call HL_Row("answers" + s + " |" + HL_Units())
endfunction

function HL_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 4 or u == hl_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function HL_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = HL_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 4 or not hl_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - hl_x)) + "," + I2S(R2I(GetOrderPointY() - hl_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = s + " at the captain at " + HL_At(GetOrderTarget())
    endif
    call HL_Row(s)
endfunction

function HL_Acquired takes nothing returns nothing
    if hl_on then
        call HL_Row(I2S(HL_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + HL_At(GetEventTargetUnit()))
    endif
endfunction

function HL_Footman takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set hl_unit[i] = CreateUnit(Player(1), 'hfoo', hl_x + x, hl_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, hl_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function HL_Acquired)
endfunction

function HL_Hit takes nothing returns nothing
    if hl_hits > 0 and hl_foe != null then
        set hl_hits = hl_hits - 1
        call HL_Row("the enemy hits " + GetUnitName(hl_hall))
        call UnitDamageTarget(hl_foe, hl_hall, 20.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
endfunction

function HL_Make takes nothing returns nothing
    set hl_unit[4] = null
    set hl_foe = null
    set hl_hits = 1
    if hl_scene == 5 then
        set hl_hits = 6
    endif
    if hl_scene >= 3 and hl_scene <= 5 then
        call HL_Row("SetCampaignAI")
        call CommandAI(Player(1), 2, 0)
    else
        call HL_Row("SetMeleeAI")
        call CommandAI(Player(1), 1, 0)
    endif
endfunction

function HL_Enemy takes nothing returns nothing
    if hl_scene == 7 then
        set hl_foe = CreateUnit(Player(0), 'hfoo', hl_x - 2300.0, hl_y + 450.0, 0.0)
    elseif hl_scene >= 3 then
        set hl_foe = CreateUnit(Player(0), 'hfoo', hl_x - 1244.0, hl_y + 330.0, 0.0)
    endif
    if hl_foe != null then
        call PauseUnit(hl_foe, true)
        call HL_Row("an enemy at " + HL_At(hl_foe))
    endif
endfunction

function HL_Late takes real y returns nothing
    call HL_Row("a new Footman, 4")
    call HL_Footman(4, 256.0, y)
endfunction

// Half seconds since the scene began.
function HL_Step takes nothing returns nothing
    local integer t = hl_step
    set hl_step = hl_step + 1
    if t == 0 then
        set hl_from = TimerGetElapsed(hl_clock)
        set hl_last = -1
        if hl_scene > 8 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-home-late.txt")
            return
        endif
        set hl_on = true
        call HL_Make()
    elseif t == 2 then
        call HL_Footman(1, 256.0, 224.0)
        call HL_Footman(2, 256.0, 288.0)
        call HL_Footman(3, 256.0, 352.0)
    elseif t == 12 then
        call HL_Enemy()
    elseif t == 16 and hl_scene == 1 then
        call HL_Late(-312.0)
    elseif t == 16 and hl_scene == 2 then
        call HL_Late(-1212.0)
    elseif t == 19 and (hl_scene == 4 or hl_scene == 6 or hl_scene == 7) then
        call HL_Row("the enemy is removed")
        call RemoveUnit(hl_foe)
        set hl_foe = null
    elseif t == 48 then
        set hl_on = false
        call HL_Clear(Player(1))
        call HL_Clear(Player(0))
        call SetWidgetLife(hl_hall, 1500.0)
        call CommandAI(Player(1), 3, 0)
    elseif t == 52 then
        set hl_scene = hl_scene + 1
        set hl_step = 0
    endif
    if t >= 13 and t < 48 and ModuloInteger(t, 2) == 1 then
        call HL_Hit()
        if t == 13 and hl_scene == 8 then
            call HL_Late(-412.0)
        endif
    endif
endfunction

function HL_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function HL_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function HL_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set hl_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set hl_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set hl_clock = CreateTimer()
    call TimerStart(hl_clock, 2000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call HL_Clear(Player(0))
    call HL_Clear(Player(1))
    call HL_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set hl_hall = CreateUnit(Player(1), 'htow', hl_x, hl_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function HL_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-home-late.ai")
    call TimerStart(CreateTimer(), 3.0, false, function HL_First)
endfunction
