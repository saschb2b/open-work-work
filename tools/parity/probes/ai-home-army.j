// What a computer's units at home do about an enemy (#3391, #2954): whom their captain takes, from how far, and when it
// lets him go. A melee script's settings. Points are relative to the computer's start location: its Town Hall stands there,
// the home of the defence captain is (256,288), that of the attack captain (-500,250). The computer has four Footmen,
// made at its home, and they are the defence captain's. The enemy is a paused Footman who comes 6 s into the scene and
// whose hits are scripted, 20 damage each. "Six hits" are one each second.
//   1 to 3    he hits nobody, 400, 600 and 800 west of the home
//   4, 5      1500 west: hits a Footman once; six hits
//   6, 7      1500 west: hits the Town Hall once; six hits
//   8         1500 west: hits a Peasant beside the Town Hall once
//   9         2560 west: six hits at the Town Hall
//   10        700 west: hits the Town Hall once
//   11        no enemy, one of the Footmen is put 1500 west of the home
//   12        as 7, and a new Footman is made 2 s after the first hit
//   13 to 15  400 west, he hits nobody: 3 s later he is killed; moved to 1500 west; removed
//   16        three Knights 400 west
//   17 to 21  three more Footmen are the attack captain's, and the enemy comes from the south, 1500 from the home:
//             17 at rest, six hits at the Town Hall; 18 on their way to (-2300,450), six hits; 19 on their way, one hit;
//             20 in a fight on their way, six hits; 21 as 17, but the four are not there
//   22        a Footman that is not paused attacks a Farm 1300 west
// Rows, each second and at a change: the script's answers and where the units are (after a unit A AImove, a attack, m
// move, s smart, + another order, nothing for none), every order a unit gets, whom it acquires, and the hits.
// Run with: python3 tools/oww.py parity ai-home-army --timeout 1200 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-home-army.ai=tools/parity/probes/ai-home-army.ai
// globals
//     integer hy_scene = 1
//     integer hy_step = 0
//     integer hy_last = -1
//     integer hy_polls = 0
//     integer hy_hits = 0
//     unit array hy_unit
//     unit hy_foe = null
//     unit hy_hall = null
//     unit hy_victim = null
//     timer hy_clock = null
//     real hy_from = 0.0
//     real hy_x = 0.0
//     real hy_y = 0.0
//     boolean hy_on = false
// endglobals

function HY_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if u != hy_hall then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function HY_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - hy_x)) + "," + I2S(R2I(GetWidgetY(w) - hy_y))
endfunction

function HY_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(hy_scene) + " " + R2SW(TimerGetElapsed(hy_clock) - hy_from, 1, 1) + " " + s)
endfunction

function HY_Doing takes unit u returns string
    local integer id = GetUnitCurrentOrder(u)
    if id == 0 then
        return ""
    elseif id == 851988 then
        return "A"
    elseif id == 851983 then
        return "a"
    elseif id == 851986 then
        return "m"
    elseif id == 851971 then
        return "s"
    endif
    return "+"
endfunction

function HY_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 7
        if hy_unit[i] != null and GetWidgetLife(hy_unit[i]) > 0.4 then
            set s = s + " " + HY_At(hy_unit[i]) + HY_Doing(hy_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function HY_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = ""
    if not hy_on then
        return
    endif
    set hy_polls = hy_polls + 1
    if n == hy_last and ModuloInteger(hy_polls, 10) != 0 then
        return
    endif
    set hy_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = s + " defence-combat"
    endif
    if ModuloInteger(n / 2, 2) == 1 then
        set s = s + " threatened"
    endif
    if ModuloInteger(n / 4, 2) == 1 then
        set s = s + " combat"
    endif
    if ModuloInteger(n / 8, 2) == 1 then
        set s = s + " retreating"
    endif
    call HY_Row("answers" + s + " |" + HY_Units())
endfunction

function HY_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 7 or u == hy_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function HY_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = HY_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 7 or not hy_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - hy_x)) + "," + I2S(R2I(GetOrderPointY() - hy_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set s = s + " at the captain at " + HY_At(GetOrderTarget())
        endif
    endif
    call HY_Row(s)
endfunction

function HY_Acquired takes nothing returns nothing
    if hy_on then
        call HY_Row(I2S(HY_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + HY_At(GetEventTargetUnit()))
    endif
endfunction

function HY_Death takes nothing returns nothing
    if hy_on then
        call HY_Row(GetUnitName(GetTriggerUnit()) + " of player " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())) + 1) + " dies")
    endif
endfunction

function HY_Foe takes integer id, real x, real y, boolean paused returns nothing
    set hy_foe = CreateUnit(Player(0), id, hy_x + x, hy_y + y, 0.0)
    call PauseUnit(hy_foe, paused)
    call HY_Row("an enemy at " + HY_At(hy_foe))
endfunction

function HY_Tell takes integer command, string name returns nothing
    call HY_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function HY_Hit takes nothing returns nothing
    if hy_foe != null and hy_victim != null and GetWidgetLife(hy_foe) > 0.4 then
        call HY_Row("the enemy hits " + GetUnitName(hy_victim))
        call UnitDamageTarget(hy_foe, hy_victim, 20.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
endfunction

function HY_Footman takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set hy_unit[i] = CreateUnit(Player(1), 'hfoo', hy_x + x, hy_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, hy_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function HY_Acquired)
endfunction

// Whether the attack captain has a group in this scene.
function HY_Two takes nothing returns boolean
    return hy_scene >= 17 and hy_scene <= 21
endfunction

function HY_Make takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > 7
        set hy_unit[i] = null
        set i = i + 1
    endloop
    set hy_foe = null
    set hy_victim = null
    set hy_hits = 0
    set i = 1
    if HY_Two() then
        loop
            exitwhen i > 3
            call HY_Footman(i, -500.0, 186.0 + 64.0 * I2R(i - 1))
            set i = i + 1
        endloop
        call HY_Tell(1, "InitAssault, AddAssault")
    endif
endfunction

// The defence captain's come a second later, so that the attack captain takes the others.
function HY_Defenders takes nothing returns nothing
    local integer i = 4
    if hy_scene == 21 then
        return
    endif
    loop
        exitwhen i > 7
        call HY_Footman(i, 256.0, 160.0 + 64.0 * I2R(i - 4))
        set i = i + 1
    endloop
endfunction

function HY_Enemy takes nothing returns nothing
    if hy_scene == 1 or (hy_scene >= 13 and hy_scene <= 15) then
        call HY_Foe('hfoo', -144.0, 288.0, true)
    elseif hy_scene == 2 then
        call HY_Foe('hfoo', -344.0, 288.0, true)
    elseif hy_scene == 3 then
        call HY_Foe('hfoo', -544.0, 288.0, true)
    elseif hy_scene == 9 then
        call HY_Foe('hfoo', -2300.0, 450.0, true)
    elseif hy_scene == 10 then
        call HY_Foe('hfoo', -444.0, 288.0, true)
    elseif hy_scene == 11 then
        call SetUnitPosition(hy_unit[7], hy_x - 1244.0, hy_y + 330.0)
        call HY_Row("Footman 7 is put at " + HY_At(hy_unit[7]))
    elseif hy_scene == 16 then
        call HY_Foe('hkni', -144.0, 224.0, true)
        call HY_Foe('hkni', -144.0, 288.0, true)
        call HY_Foe('hkni', -144.0, 352.0, true)
    elseif HY_Two() then
        call HY_Foe('hfoo', 256.0, -1212.0, true)
    elseif hy_scene == 22 then
        set hy_victim = CreateUnit(Player(1), 'hhou', hy_x - 1024.0, hy_y + 576.0, 270.0)
        call HY_Row("a Farm at " + HY_At(hy_victim))
        call HY_Foe('hfoo', -1244.0, 576.0, false)
        call IssueTargetOrder(hy_foe, "attack", hy_victim)
    else
        call HY_Foe('hfoo', -1244.0, 330.0, true)
    endif
    if hy_scene == 4 or hy_scene == 5 then
        set hy_victim = hy_unit[5]
    elseif (hy_scene >= 6 and hy_scene <= 12 and hy_scene != 11 and hy_scene != 8) or HY_Two() then
        set hy_victim = hy_hall
    elseif hy_scene == 8 then
        set hy_victim = CreateUnit(Player(1), 'hpea', hy_x + 320.0, hy_y - 128.0, 270.0)
        call PauseUnit(hy_victim, true)
    endif
    if hy_victim != null and hy_scene != 22 then
        set hy_hits = 1
        if hy_scene == 5 or hy_scene == 7 or hy_scene == 9 or hy_scene == 12 or (HY_Two() and hy_scene != 19) then
            set hy_hits = 6
        endif
    endif
endfunction

function HY_Later takes nothing returns nothing
    if hy_scene == 13 then
        call KillUnit(hy_foe)
    elseif hy_scene == 14 then
        call SetUnitPosition(hy_foe, hy_x - 1244.0, hy_y + 330.0)
        call HY_Row("the enemy is moved to " + HY_At(hy_foe))
    elseif hy_scene == 15 then
        call HY_Row("the enemy is removed")
        call RemoveUnit(hy_foe)
        set hy_foe = null
    endif
endfunction

// Half seconds since the scene began.
function HY_Step takes nothing returns nothing
    local integer t = hy_step
    set hy_step = hy_step + 1
    if t == 0 then
        set hy_from = TimerGetElapsed(hy_clock)
        set hy_last = -1
        if hy_scene > 22 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-home-army.txt")
            return
        endif
        set hy_on = true
        call HY_Make()
    elseif t == 2 then
        call HY_Defenders()
    elseif t == 5 and hy_scene == 20 then
        call HY_Foe('hfoo', -1700.0, 383.0, true)
    elseif t == 6 and hy_scene >= 18 and hy_scene <= 20 then
        call HY_Tell(2, "CaptainAttack")
    elseif t == 12 then
        call HY_Enemy()
    elseif t == 17 and hy_scene == 12 then
        call HY_Row("a new Footman, 1")
        call HY_Footman(1, 256.0, -300.0)
    elseif t == 18 then
        call HY_Later()
    elseif t == 40 then
        set hy_on = false
        call HY_Clear(Player(1))
        call HY_Clear(Player(0))
        call SetWidgetLife(hy_hall, 1500.0)
        call CommandAI(Player(1), 3, 0)
    elseif t == 44 then
        set hy_scene = hy_scene + 1
        set hy_step = 0
    endif
    if t >= 13 and t < 40 and hy_hits > 0 and ModuloInteger(t, 2) == 1 then
        set hy_hits = hy_hits - 1
        call HY_Hit()
    endif
endfunction

function HY_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function HY_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function HY_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set hy_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set hy_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set hy_clock = CreateTimer()
    call TimerStart(hy_clock, 2000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call HY_Clear(Player(0))
    call HY_Clear(Player(1))
    call HY_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set hy_hall = CreateUnit(Player(1), 'htow', hy_x, hy_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function HY_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function HY_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-home-army.ai")
    call TimerStart(CreateTimer(), 3.0, false, function HY_First)
endfunction
