// What a computer's Footman does after a step back from a blow (SetUnitsFlee) while a captain leads it (#1372, #3391).
// Points are relative to the computer's start location, where its Town Hall stands. The home of both captains is
// (-500,250). Footmen 1 to 3 are made there 1 s into the scene, and 1 is held at 100 life, so that it steps back from every
// blow. An enemy Footman is made beside it 5 s into the scene, attacks nobody but it, loses no life and is removed at 15 s.
//   1, 2      the three are at rest at home, the defence captain's: the enemy can be hurt; he is invulnerable
//   3, 4      1 is made only at 4.5 s, 1500 south of the home, and is not near its captain: as 1; as 2
//   5, 6      the three are a wave, sent out to (-2300,450) at 3 s: as 1; as 2
// Rows, each second and at a change: the script's answers and where the units are (after a unit A AImove, a attack, m
// move, + another order, nothing for none), every order a unit gets, whom it acquires, and the blows 1 takes.
// Run with: python3 tools/oww.py parity ai-captain-step --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-step.ai=tools/parity/probes/ai-captain-step.ai
// globals
//     integer cs_scene = 1
//     integer cs_step = 0
//     integer cs_last = -1
//     integer cs_polls = 0
//     unit array cs_unit
//     unit cs_foe = null
//     unit cs_hall = null
//     timer cs_clock = null
//     real cs_from = 0.0
//     real cs_x = 0.0
//     real cs_y = 0.0
//     boolean cs_on = false
// endglobals

function CS_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if u != cs_hall then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function CS_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cs_x)) + "," + I2S(R2I(GetWidgetY(w) - cs_y))
endfunction

function CS_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cs_scene) + " " + R2SW(TimerGetElapsed(cs_clock) - cs_from, 1, 2) + " " + s)
endfunction

function CS_Doing takes unit u returns string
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

function CS_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cs_unit[i] != null then
            set s = s + " " + CS_At(cs_unit[i]) + CS_Doing(cs_unit[i])
        endif
        set i = i + 1
    endloop
    if cs_foe != null then
        set s = s + " enemy " + CS_At(cs_foe)
    endif
    return s
endfunction

function CS_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = ""
    if not cs_on then
        return
    endif
    if cs_unit[1] != null then
        call SetWidgetLife(cs_unit[1], 100.0)
        call SetWidgetLife(cs_unit[2], 420.0)
        call SetWidgetLife(cs_unit[3], 420.0)
    endif
    if cs_foe != null then
        call SetWidgetLife(cs_foe, 420.0)
    endif
    set cs_polls = cs_polls + 1
    if n == cs_last and ModuloInteger(cs_polls, 10) != 0 then
        return
    endif
    set cs_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = s + " combat"
    endif
    if n / 2 == 1 then
        set s = s + " defence-combat"
    endif
    call CS_Row("answers" + s + " |" + CS_Units())
endfunction

function CS_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 3 or u == cs_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function CS_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = CS_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 3 or not cs_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - cs_x)) + "," + I2S(R2I(GetOrderPointY() - cs_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = s + " at the captain at " + CS_At(GetOrderTarget())
    endif
    call CS_Row(s + " from " + CS_At(GetTriggerUnit()))
endfunction

function CS_Acquired takes nothing returns nothing
    if cs_on then
        call CS_Row(I2S(CS_Who(GetTriggerUnit())) + " acquires at " + CS_At(GetEventTargetUnit()))
    endif
endfunction

function CS_Struck takes nothing returns nothing
    if cs_on then
        call CS_Row("1 is hit, the enemy at " + CS_At(cs_foe))
    endif
endfunction

function CS_Footman takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set cs_unit[i] = CreateUnit(Player(1), 'hfoo', cs_x + x, cs_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, cs_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function CS_Acquired)
    if i == 1 then
        set t = CreateTrigger()
        call TriggerRegisterUnitEvent(t, cs_unit[1], EVENT_UNIT_DAMAGED)
        call TriggerAddAction(t, function CS_Struck)
        call SetWidgetLife(cs_unit[1], 100.0)
    endif
endfunction

function CS_Enemy takes nothing returns nothing
    set cs_foe = CreateUnit(Player(0), 'hfoo', GetUnitX(cs_unit[1]) - 100.0, GetUnitY(cs_unit[1]) - 40.0, 0.0)
    if ModuloInteger(cs_scene, 2) == 0 then
        call SetUnitInvulnerable(cs_foe, true)
    endif
    call IssueTargetOrder(cs_foe, "attack", cs_unit[1])
    call CS_Row("an enemy at " + CS_At(cs_foe))
endfunction

// Half seconds since the scene began.
function CS_Step takes nothing returns nothing
    local integer t = cs_step
    set cs_step = cs_step + 1
    if t == 0 then
        set cs_from = TimerGetElapsed(cs_clock)
        set cs_last = -1
        if cs_scene > 6 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-step.txt")
            return
        endif
        set cs_on = true
    elseif t == 2 then
        if cs_scene != 3 and cs_scene != 4 then
            call CS_Footman(1, -500.0, 250.0)
        endif
        call CS_Footman(2, -500.0, 186.0)
        call CS_Footman(3, -500.0, 314.0)
    elseif t == 5 and cs_scene >= 5 then
        call CommandAI(Player(1), 1, 3)
    elseif t == 6 and cs_scene >= 5 then
        call CommandAI(Player(1), 2, 0)
    elseif t == 9 and (cs_scene == 3 or cs_scene == 4) then
        call CS_Footman(1, -500.0, -1250.0)
    elseif t == 10 then
        call CS_Enemy()
    elseif t == 30 then
        call CS_Row("the enemy is removed")
        call RemoveUnit(cs_foe)
        set cs_foe = null
    elseif t == 40 then
        set cs_on = false
        call CS_Clear(Player(1))
        call CS_Clear(Player(0))
        set cs_unit[1] = null
        set cs_unit[2] = null
        set cs_unit[3] = null
        call CommandAI(Player(1), 3, 0)
    elseif t == 45 then
        set cs_scene = cs_scene + 1
        set cs_step = 0
    endif
endfunction

function CS_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CS_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CS_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cs_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cs_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cs_clock = CreateTimer()
    call TimerStart(cs_clock, 2000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CS_Clear(Player(0))
    call CS_Clear(Player(1))
    call CS_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set cs_hall = CreateUnit(Player(1), 'htow', cs_x, cs_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CS_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-step.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CS_First)
endfunction
