// Whom the attack captain fights, what its group is told then and when CaptainInCombat answers yes (#2139, #1734).
// Points are relative to the computer's start location: the home is (-500,250), the goal (-2300,450). Three Footmen;
// their enemies are paused and stand 300 beside the captain's way at (-1700,683) unless another place is named. A trip
// comes first, so that the captain is no new one.
//   1 to 5    at rest: a Footman 300 away; a Farm 400 away; a Footman beside a member 800 off; a blow by its own side; a
//             hit from (-1232,2032)
//   6, 7      on the way: a blow by its own side; a hit from there
//   8 to 11   on the way, an enemy beside it: a second one, nearer, 2.5 s later; the enemy is moved 350; it is moved to
//             (-1232,2032); a hit from there comes while they fight
//   12        on the way, two Footmen that fight back
//   13        on the way home, a hit by an enemy 150 beside
//   14        at rest without a group, a Footman 300 away
//   15 to 17  the defence captain: a Footman 250 from its three, a blow by its own side, a hit from (-1232,2032)
//   18 to 20  at rest: a second hit from (-1232,2032) a second after the first; a Footman beside a member 1500 off; the
//             Footman 300 away is moved to (-1232,2032) 3 s into the fight
//   21        on the way home, an enemy 150 beside that hits nobody
//   22, 23    on the way home from an enemy that died, an enemy 150 beside: it hits; it hits nobody
// Rows, each half second and at a change: the script's answers, where the captain and its members are (after a member A
// AImove, a attack, m move, s smart, + another order, nothing for none), every order a member gets and whom it acquires.
// Run with: python3 tools/oww.py parity ai-captain-combat --timeout 900 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-combat.ai=tools/parity/probes/ai-captain-combat.ai
// globals
//     integer cf_scene = 0
//     integer cf_step = 0
//     integer cf_last = -1
//     integer cf_polls = 0
//     unit array cf_unit
//     unit cf_foe = null
//     widget cf_captain = null
//     timer cf_clock = null
//     real cf_from = 0.0
//     real cf_x = 0.0
//     real cf_y = 0.0
//     boolean cf_on = false
// endglobals

function CF_Clear takes player p returns nothing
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

function CF_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cf_x)) + "," + I2S(R2I(GetWidgetY(w) - cf_y))
endfunction

function CF_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cf_scene) + " " + R2SW(TimerGetElapsed(cf_clock) - cf_from, 1, 1) + " " + s)
endfunction

function CF_Doing takes unit u returns string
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

function CF_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cf_unit[i] != null and GetWidgetLife(cf_unit[i]) > 0.4 then
            set s = s + " " + CF_At(cf_unit[i]) + CF_Doing(cf_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CF_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cf_on then
        return
    endif
    set cf_polls = cf_polls + 1
    if n == cf_last and ModuloInteger(cf_polls, 5) != 0 then
        return
    endif
    set cf_last = n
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
    if ModuloInteger(bits / 16, 2) == 1 then
        set s = s + " defence-combat"
    endif
    if ModuloInteger(bits / 32, 2) == 1 then
        set s = s + " threatened"
    endif
    call CF_Row(s + " | " + CF_At(cf_captain) + " |" + CF_Units())
endfunction

function CF_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 3 or u == cf_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function CF_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = CF_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 3 or not cf_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - cf_x)) + "," + I2S(R2I(GetOrderPointY() - cf_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set cf_captain = GetOrderTarget()
            set s = s + " at the captain at " + CF_At(cf_captain)
        endif
    endif
    call CF_Row(s)
endfunction

function CF_Acquired takes nothing returns nothing
    if cf_on then
        call CF_Row(I2S(CF_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + CF_At(GetEventTargetUnit()))
    endif
endfunction

function CF_Death takes nothing returns nothing
    if cf_on then
        call CF_Row(GetUnitName(GetTriggerUnit()) + " of player " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())) + 1) + " dies")
    endif
endfunction

function CF_Foe takes real x, real y, boolean paused returns nothing
    set cf_foe = CreateUnit(Player(0), 'hfoo', cf_x + x, cf_y + y, 0.0)
    call PauseUnit(cf_foe, paused)
    call CF_Row("an enemy at " + CF_At(cf_foe))
endfunction

function CF_Tell takes integer command, string name returns nothing
    call CF_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CF_Hit takes unit from, string name returns nothing
    call CF_Row(name)
    call UnitDamageTarget(from, cf_unit[2], 20.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
endfunction

// The pathing puts it at (-1232,2032).
function CF_FarHit takes nothing returns nothing
    call CF_Foe(-500.0, 3000.0, true)
    call CF_Hit(cf_foe, "hit from there")
endfunction

function CF_Gone takes nothing returns nothing
    call CF_Row("the enemy is removed")
    call RemoveUnit(cf_foe)
    set cf_foe = null
endfunction

function CF_Defends takes nothing returns boolean
    return cf_scene >= 15 and cf_scene <= 17
endfunction

function CF_Marches takes nothing returns boolean
    return cf_scene == 0 or (cf_scene >= 6 and cf_scene <= 13) or cf_scene >= 21
endfunction

function CF_Make takes nothing returns nothing
    local integer i = 1
    local real x = cf_x - 600.0
    local real y = cf_y + 250.0
    local trigger t
    if CF_Defends() then
        set x = cf_x + 256.0
        set y = cf_y + 288.0
    endif
    loop
        exitwhen i > 3
        set cf_unit[i] = null
        if cf_scene != 14 then
            set cf_unit[i] = CreateUnit(Player(1), 'hfoo', x, y + 64.0 * (i - 2), 180.0)
            set t = CreateTrigger()
            call TriggerRegisterUnitEvent(t, cf_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
            call TriggerAddAction(t, function CF_Acquired)
        endif
        set i = i + 1
    endloop
    set cf_foe = null
    if cf_scene >= 8 and cf_scene <= 11 then
        call CF_Foe(-1700.0, 683.0, true)
    elseif cf_scene == 12 then
        call CF_Foe(-1700.0, 330.0, false)
        call CF_Foe(-1700.0, 430.0, false)
    elseif cf_scene == 22 or cf_scene == 23 then
        call CF_Foe(-1700.0, 330.0, true)
    endif
endfunction

function CF_End takes nothing returns integer
    if cf_scene == 12 then
        return 44
    endif
    return 30
endfunction

// Four seconds in, at rest.
function CF_Rest takes nothing returns nothing
    if cf_scene == 1 or cf_scene == 14 or cf_scene == 20 then
        call CF_Foe(-800.0, 250.0, true)
    elseif cf_scene == 2 then
        set cf_foe = CreateUnit(Player(0), 'hhou', cf_x - 900.0, cf_y + 250.0, 270.0)
        call CF_Row("an enemy Farm at " + CF_At(cf_foe))
    elseif cf_scene == 3 then
        call SetUnitPosition(cf_unit[1], cf_x - 1300.0, cf_y + 250.0)
        call CF_Foe(-1400.0, 250.0, true)
    elseif cf_scene == 19 then
        call SetUnitPosition(cf_unit[1], cf_x - 2000.0, cf_y + 250.0)
        call CF_Foe(-2100.0, 250.0, true)
    elseif cf_scene == 4 or cf_scene == 16 then
        call CF_Hit(cf_unit[3], "hit by its own side")
    elseif cf_scene == 5 or cf_scene == 17 or cf_scene == 18 then
        call CF_FarHit()
    elseif cf_scene == 15 then
        call CF_Foe(500.0, 288.0, true)
    endif
endfunction

function CF_Moved takes real x, real y returns nothing
    call SetUnitPosition(cf_foe, cf_x + x, cf_y + y)
    call CF_Row("the enemy is moved to " + CF_At(cf_foe))
endfunction

// Half seconds since the scene began. The march starts at 5.
function CF_March takes integer t returns nothing
    if t == 5 then
        call CF_Tell(2, "CaptainAttack")
    elseif t == 12 and cf_scene == 6 then
        call CF_Hit(cf_unit[3], "hit by its own side")
    elseif t == 12 and cf_scene == 7 then
        call CF_FarHit()
    elseif t == 14 and cf_scene == 9 then
        call CF_Moved(-2050.0, 683.0)
    elseif t == 14 and cf_scene == 10 then
        call CF_Moved(-500.0, 3000.0)
    elseif t == 16 and cf_scene == 8 then
        call CF_Foe(GetUnitX(cf_unit[2]) - cf_x + 150.0, GetUnitY(cf_unit[2]) - cf_y - 100.0, true)
    elseif t == 16 and cf_scene == 11 then
        call CF_FarHit()
    elseif t == 15 and (cf_scene == 0 or cf_scene == 13 or cf_scene == 21) then
        call CF_Tell(5, "CaptainGoHome")
    elseif t == 16 and (cf_scene == 22 or cf_scene == 23) then
        call KillUnit(cf_foe)
    elseif t == 17 and (cf_scene == 13 or cf_scene >= 21) then
        call CF_Foe(GetUnitX(cf_unit[2]) - cf_x, GetUnitY(cf_unit[2]) - cf_y - 150.0, true)
        if cf_scene == 13 or cf_scene == 22 then
            call CF_Hit(cf_foe, "hit by it")
        endif
    elseif t == 20 and cf_scene == 7 then
        call CF_Gone()
    endif
endfunction

// Half seconds since the scene began.
function CF_Step takes nothing returns nothing
    local integer t = cf_step
    set cf_step = cf_step + 1
    if t == 0 then
        set cf_from = TimerGetElapsed(cf_clock)
        set cf_on = true
        set cf_last = -1
        if cf_scene > 23 then
            set cf_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-combat.txt")
            return
        endif
        call CF_Make()
    elseif t == CF_End() then
        set cf_on = false
        call CF_Clear(Player(1))
        call CF_Clear(Player(0))
        call CommandAI(Player(1), 4, 0)
    elseif t == CF_End() + 4 then
        set cf_scene = cf_scene + 1
        set cf_step = 0
    elseif t > CF_End() then
        return
    elseif t == 1 and CF_Defends() then
        call CF_Tell(3, "AddDefenders")
    elseif t == 1 and cf_scene != 14 then
        call CF_Tell(1, "InitAssault, AddAssault")
    elseif CF_Marches() then
        call CF_March(t)
    elseif t == 8 then
        call CF_Rest()
    elseif t == 10 and cf_scene == 18 then
        call CF_Hit(cf_foe, "hit from there")
    elseif t == 14 and cf_scene == 20 then
        call CF_Moved(-500.0, 3000.0)
    elseif t == 20 and cf_foe != null then
        call CF_Gone()
    endif
endfunction

function CF_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CF_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CF_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cf_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cf_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cf_clock = CreateTimer()
    call TimerStart(cf_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CF_Clear(Player(0))
    call CF_Clear(Player(1))
    call CF_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cf_x, cf_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CF_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CF_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-combat.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CF_First)
endfunction
