// What ends the fight of an attack captain and what its script's calls do to it (#2139, #1734). The scene is
// ai-captain-combat.j's: from the computer's start location the home is (-500,250) and the goal (-2300,450), three
// Footmen, and a paused enemy Footman 300 beside the captain's way at (-1700,683), taken about 8 s in.
//   1, 2      at rest, an enemy 300 away: it is killed after 6 s; CaptainAttack 2.5 s into the fight
//   3         AttackMoveKill at a Peasant at the goal, called again 10.5 s in, and the enemy dies at 13 s
//   4         CaptainAttack, called again 10.5 s in, and the enemy dies at 13 s
//   5 to 9    CaptainAttack, and 10.5 s in: CaptainGoHome; AddAssault of a fourth Footman; the enemy turns
//             invulnerable; it turns invisible; it walks off to (-1232,2032)
//   10 to 12  CaptainAttack past another enemy there: Neutral Hostile's Footman; its Kobold, asleep; a Gryphon Rider
// Rows, each half second and at a change: the script's answers, where the captain and its members are (after a member A
// AImove, a attack, m move, s smart, + another order, nothing for none), every order a member gets and whom it acquires.
// Run with: python3 tools/oww.py parity ai-captain-fight --timeout 600 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-fight.ai=tools/parity/probes/ai-captain-fight.ai
// globals
//     integer ck_scene = 0
//     integer ck_step = 0
//     integer ck_last = -1
//     integer ck_polls = 0
//     unit array ck_unit
//     unit ck_foe = null
//     widget ck_captain = null
//     timer ck_clock = null
//     real ck_from = 0.0
//     real ck_x = 0.0
//     real ck_y = 0.0
//     boolean ck_on = false
// endglobals

function CK_Clear takes player p returns nothing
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

function CK_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - ck_x)) + "," + I2S(R2I(GetWidgetY(w) - ck_y))
endfunction

function CK_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(ck_scene) + " " + R2SW(TimerGetElapsed(ck_clock) - ck_from, 1, 1) + " " + s)
endfunction

function CK_Doing takes unit u returns string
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

function CK_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 4
        if ck_unit[i] != null and GetWidgetLife(ck_unit[i]) > 0.4 then
            set s = s + " " + CK_At(ck_unit[i]) + CK_Doing(ck_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CK_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not ck_on then
        return
    endif
    set ck_polls = ck_polls + 1
    if n == ck_last and ModuloInteger(ck_polls, 5) != 0 then
        return
    endif
    set ck_last = n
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
    call CK_Row(s + " | " + CK_At(ck_captain) + " |" + CK_Units())
endfunction

function CK_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 4 or u == ck_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function CK_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = CK_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 4 or not ck_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - ck_x)) + "," + I2S(R2I(GetOrderPointY() - ck_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set ck_captain = GetOrderTarget()
            set s = s + " at the captain at " + CK_At(ck_captain)
        endif
    endif
    call CK_Row(s)
endfunction

function CK_Acquired takes nothing returns nothing
    if ck_on then
        call CK_Row(I2S(CK_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + CK_At(GetEventTargetUnit()))
    endif
endfunction

function CK_Death takes nothing returns nothing
    if ck_on then
        call CK_Row(GetUnitName(GetTriggerUnit()) + " of player " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())) + 1) + " dies")
    endif
endfunction

function CK_Tell takes integer command, string name returns nothing
    call CK_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CK_Member takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set ck_unit[i] = CreateUnit(Player(1), 'hfoo', ck_x + x, ck_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, ck_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function CK_Acquired)
endfunction

function CK_Foe takes player p, integer id, real x, real y returns nothing
    set ck_foe = CreateUnit(p, id, ck_x + x, ck_y + y, 0.0)
    call PauseUnit(ck_foe, id != 'nkob')
    call CK_Row("an enemy " + GetUnitName(ck_foe) + " at " + CK_At(ck_foe))
endfunction

function CK_Make takes nothing returns nothing
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call CK_Member(1, -600.0, 186.0)
    call CK_Member(2, -600.0, 250.0)
    call CK_Member(3, -600.0, 314.0)
    set ck_unit[4] = null
    set ck_foe = null
    if ck_scene == 3 then
        call PauseUnit(CreateUnit(Player(0), 'hpea', ck_x - 2300.0, ck_y + 450.0, 0.0), true)
    endif
    if ck_scene >= 3 and ck_scene <= 9 then
        call CK_Foe(Player(0), 'hfoo', -1700.0, 683.0)
    elseif ck_scene == 10 then
        call CK_Foe(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -1700.0, 683.0)
    elseif ck_scene == 11 then
        call CK_Foe(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', -1700.0, 683.0)
    elseif ck_scene == 12 then
        call CK_Foe(Player(0), 'hgry', -1700.0, 683.0)
    endif
endfunction

// 10.5 s in, 2 to 2.5 s after the captain took its enemy.
function CK_Middle takes nothing returns nothing
    if ck_scene == 3 then
        call CK_Tell(3, "AttackMoveKill again")
    elseif ck_scene == 4 then
        call CK_Tell(2, "CaptainAttack again")
    elseif ck_scene == 5 then
        call CK_Tell(5, "CaptainGoHome")
    elseif ck_scene == 6 then
        call CK_Member(4, -1900.0, 250.0)
        call CK_Tell(6, "InitAssault, AddAssault of a fourth")
    elseif ck_scene == 7 then
        call CK_Row("the enemy is invulnerable")
        call SetUnitInvulnerable(ck_foe, true)
    elseif ck_scene == 8 then
        call CK_Row("the enemy is invisible")
        call UnitAddAbility(ck_foe, 'Apiv')
    elseif ck_scene == 9 then
        call CK_Row("the enemy walks off")
        call PauseUnit(ck_foe, false)
        call IssuePointOrder(ck_foe, "move", ck_x - 1232.0, ck_y + 2032.0)
    endif
endfunction

// Half seconds since the scene began. A march starts at 5.
function CK_Step takes nothing returns nothing
    local integer t = ck_step
    set ck_step = ck_step + 1
    if t == 0 then
        set ck_from = TimerGetElapsed(ck_clock)
        set ck_on = true
        set ck_last = -1
        if ck_scene > 12 then
            set ck_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-fight.txt")
            return
        endif
        call CK_Make()
    elseif t == 32 then
        set ck_on = false
        call CK_Clear(Player(1))
        call CK_Clear(Player(0))
        call CK_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
        call CommandAI(Player(1), 4, 0)
    elseif t == 36 then
        set ck_scene = ck_scene + 1
        set ck_step = 0
    elseif t > 32 then
        return
    elseif t == 1 then
        call CK_Tell(1, "InitAssault, AddAssault")
    elseif t == 5 and ck_scene == 3 then
        call CK_Tell(3, "AttackMoveKill")
    elseif t == 5 and ck_scene != 1 and ck_scene != 2 then
        call CK_Tell(2, "CaptainAttack")
    elseif t == 8 and (ck_scene == 1 or ck_scene == 2) then
        call CK_Foe(Player(0), 'hfoo', -800.0, 250.0)
    elseif t == 13 and ck_scene == 2 then
        call CK_Tell(2, "CaptainAttack")
    elseif t == 15 and ck_scene == 0 then
        call CK_Tell(5, "CaptainGoHome")
    elseif (t == 20 and ck_scene == 1) or (t == 26 and (ck_scene == 3 or ck_scene == 4)) then
        call KillUnit(ck_foe)
    elseif t == 21 then
        call CK_Middle()
    endif
endfunction

function CK_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CK_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CK_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set ck_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ck_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ck_clock = CreateTimer()
    call TimerStart(ck_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CK_Clear(Player(0))
    call CK_Clear(Player(1))
    call CK_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', ck_x, ck_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CK_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CK_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-fight.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CK_First)
endfunction
