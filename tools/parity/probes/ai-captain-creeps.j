// An attack captain at sleeping creeps, at an enemy nobody in its group can hit, and when the enemy is gone in the middle
// of the fight (#2139, #1734). The scene is ai-captain-combat.j's: from the computer's start location the home is
// (-500,250) and the goal (-2300,450), three Footmen. The Kobolds are Neutral Hostile's.
//   1 to 3    AttackMoveKill at a Kobold at the goal: asleep; asleep with another one 250 beside it; both at noon
//   4, 5      CaptainAttack: at a sleeping Kobold's place; past one 100 beside the way
//   6         AttackMoveKill every 3 s at a Kobold at the goal, and a paused Footman 400 beside the way halfway
//   7, 8      a Gryphon Rider that is paused hits a member: 300 from it at rest; beside the way
//   9, 10     the group fights a paused Footman and he is removed: at rest; on the way
// Rows, each half second and at a change: the script's answers, where the captain and its members are (after a member A
// AImove, a attack, m move, s smart, + another order, nothing for none), every order a member gets and whom it acquires.
// Run with: python3 tools/oww.py parity ai-captain-creeps --timeout 600 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-creeps.ai=tools/parity/probes/ai-captain-creeps.ai
// globals
//     integer cz_scene = 1
//     integer cz_step = 0
//     integer cz_last = -1
//     integer cz_polls = 0
//     unit array cz_unit
//     unit cz_foe = null
//     widget cz_captain = null
//     timer cz_clock = null
//     real cz_from = 0.0
//     real cz_x = 0.0
//     real cz_y = 0.0
//     boolean cz_on = false
// endglobals

function CZ_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) != 'htow' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function CZ_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cz_x)) + "," + I2S(R2I(GetWidgetY(w) - cz_y))
endfunction

function CZ_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cz_scene) + " " + R2SW(TimerGetElapsed(cz_clock) - cz_from, 1, 1) + " " + s)
endfunction

function CZ_Doing takes unit u returns string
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

function CZ_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cz_unit[i] != null and GetWidgetLife(cz_unit[i]) > 0.4 then
            set s = s + " " + CZ_At(cz_unit[i]) + CZ_Doing(cz_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CZ_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cz_on then
        return
    endif
    set cz_polls = cz_polls + 1
    if n == cz_last and ModuloInteger(cz_polls, 5) != 0 then
        return
    endif
    set cz_last = n
    if ModuloInteger(bits, 2) == 1 then
        set s = s + " home"
    endif
    if ModuloInteger(bits / 2, 2) == 1 then
        set s = s + " goal"
    endif
    if ModuloInteger(bits / 4, 2) == 1 then
        set s = s + " retreating"
    endif
    if ModuloInteger(bits / 8, 2) == 1 then
        set s = s + " combat"
    endif
    call CZ_Row(s + " | " + CZ_At(cz_captain) + " |" + CZ_Units())
endfunction

function CZ_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 3 or u == cz_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function CZ_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = CZ_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 3 or not cz_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - cz_x)) + "," + I2S(R2I(GetOrderPointY() - cz_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set cz_captain = GetOrderTarget()
            set s = s + " at the captain at " + CZ_At(cz_captain)
        endif
    endif
    call CZ_Row(s)
endfunction

function CZ_Acquired takes nothing returns nothing
    if cz_on then
        call CZ_Row(I2S(CZ_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + CZ_At(GetEventTargetUnit()))
    endif
endfunction

function CZ_Death takes nothing returns nothing
    if cz_on then
        call CZ_Row(GetUnitName(GetTriggerUnit()) + " of player " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())) + 1) + " dies")
    endif
endfunction

function CZ_Tell takes integer command, string name returns nothing
    call CZ_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CZ_Member takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set cz_unit[i] = CreateUnit(Player(1), 'hfoo', cz_x + x, cz_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, cz_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function CZ_Acquired)
endfunction

function CZ_Foe takes player p, integer id, real x, real y returns nothing
    set cz_foe = CreateUnit(p, id, cz_x + x, cz_y + y, 0.0)
    call PauseUnit(cz_foe, id != 'nkob')
    call CZ_Row("an enemy " + GetUnitName(cz_foe) + " at " + CZ_At(cz_foe))
endfunction

function CZ_Hit takes integer i returns nothing
    call CZ_Row("it hits " + I2S(i))
    call UnitDamageTarget(cz_foe, cz_unit[i], 20.0, true, true, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
endfunction

function CZ_Gone takes nothing returns nothing
    call CZ_Row("the enemy is removed")
    call RemoveUnit(cz_foe)
endfunction

function CZ_Make takes nothing returns nothing
    if cz_scene == 3 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    else
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    endif
    call CZ_Member(1, -600.0, 186.0)
    call CZ_Member(2, -600.0, 250.0)
    call CZ_Member(3, -600.0, 314.0)
    set cz_foe = null
    if cz_scene == 2 or cz_scene == 3 then
        call CZ_Foe(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', -2300.0, 700.0)
    endif
    if cz_scene <= 4 or cz_scene == 6 then
        call CZ_Foe(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', -2300.0, 450.0)
    elseif cz_scene == 5 then
        call CZ_Foe(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', -1700.0, 280.0)
    elseif cz_scene == 10 then
        call CZ_Foe(Player(0), 'hfoo', -1700.0, 683.0)
    endif
    if cz_scene == 6 then
        call CZ_Foe(Player(0), 'hfoo', -1300.0, 600.0)
    endif
endfunction

function CZ_Kills takes nothing returns boolean
    return cz_scene <= 3 or cz_scene == 6
endfunction

// Half seconds since the scene began. A march starts at 5.
function CZ_Step takes nothing returns nothing
    local integer t = cz_step
    set cz_step = cz_step + 1
    if t == 0 then
        set cz_from = TimerGetElapsed(cz_clock)
        set cz_on = true
        set cz_last = -1
        if cz_scene > 10 then
            set cz_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-creeps.txt")
            return
        endif
        call CZ_Make()
    elseif t == 44 then
        set cz_on = false
        call CZ_Clear(Player(1))
        call CZ_Clear(Player(0))
        call CZ_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
        call CommandAI(Player(1), 4, 0)
    elseif t == 48 then
        set cz_scene = cz_scene + 1
        set cz_step = 0
    elseif t > 44 then
        return
    elseif t == 1 then
        call CZ_Tell(1, "InitAssault, AddAssault")
    elseif CZ_Kills() and (t == 5 or (cz_scene == 6 and t > 5 and t < 42 and ModuloInteger(t, 6) == 5)) then
        call CZ_Tell(3, "AttackMoveKill")
    elseif t == 5 and cz_scene != 7 and cz_scene != 9 then
        call CZ_Tell(2, "CaptainAttack")
    elseif t == 8 and cz_scene == 9 then
        call CZ_Foe(Player(0), 'hfoo', -800.0, 250.0)
    elseif t == 8 and cz_scene == 7 then
        call CZ_Foe(Player(0), 'hgry', -800.0, 250.0)
        call CZ_Hit(2)
    elseif t == 12 and cz_scene == 8 then
        call CZ_Foe(Player(0), 'hgry', -1500.0, 500.0)
        call CZ_Hit(2)
    elseif (t == 14 and cz_scene == 9) or (t == 24 and cz_scene == 10) then
        call CZ_Gone()
    endif
endfunction

function CZ_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CZ_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CZ_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cz_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cz_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cz_clock = CreateTimer()
    call TimerStart(cz_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CZ_Clear(Player(0))
    call CZ_Clear(Player(1))
    call CZ_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cz_x, cz_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CZ_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CZ_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-creeps.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CZ_First)
endfunction
