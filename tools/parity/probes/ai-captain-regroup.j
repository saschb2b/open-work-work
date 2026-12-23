// How an attack captain keeps its group together (#3389), where ai-captain-stray.j leaves it open. The scene is that
// probe's: from the computer's start location the home is (-500,250) and the goal (-2300,450), three Footmen. The script
// is a melee script but for the scenes that say so.
//   0         a first trip: out at 2.5 s, called home at 7.5 s
//   1         a campaign's script; on the way at 7 s member 1 is put 1500 behind the captain
//   2         at rest at 4 s members 1 and 2 are put 1500 off
//   3, 4      on the way at 7 s member 1 is put inside a ring of path blockers; the same with a campaign's script
//   5         twelve Footmen; on the way at 7 s member 1 is put 1500 behind
//   6         the three stand 300 from the captain, and AddAssault and CaptainAttack come in one tick
//   7         in a fight at (-1700,683) member 1 is sent at an enemy of its own 1000 from the captain at 10 s, member 2 at
//             one 1200 from it at 14 s
//   8         member 1 is a Mortar Team; on the way at 7 s it is put 1500 behind
//   9         on the way at 7 s member 1 is put 1500 behind; it is killed at 8.5 s
//   10        member 1 is a Paladin; it is killed on the way at 7 s and revived near the home at 9 s
//   11        their enemy at (-2192,720) is killed at 13 s, and all three have speed 150 from then on: the captain is home
//             long before them
// Rows, each half second and at a change: the script's answers, where the captain and its members are (after a member A
// AImove, a attack, m move, s smart, + another order, nothing for none) and every order a member gets.
// Run with: python3 tools/oww.py parity ai-captain-regroup --timeout 600 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-regroup.ai=tools/parity/probes/ai-captain-regroup.ai
// globals
//     integer rj_scene = 0
//     integer rj_step = 0
//     integer rj_last = -1
//     integer rj_polls = 0
//     unit array rj_unit
//     integer rj_walls = 0
//     destructable array rj_wall
//     unit rj_foe = null
//     widget rj_captain = null
//     timer rj_clock = null
//     real rj_from = 0.0
//     real rj_x = 0.0
//     real rj_y = 0.0
//     boolean rj_on = false
// endglobals

function RJ_Clear takes player p returns nothing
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

function RJ_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - rj_x)) + "," + I2S(R2I(GetWidgetY(w) - rj_y))
endfunction

function RJ_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(rj_scene) + " " + R2SW(TimerGetElapsed(rj_clock) - rj_from, 1, 1) + " " + s)
endfunction

function RJ_Doing takes unit u returns string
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

function RJ_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        set s = s + " " + RJ_At(rj_unit[i]) + RJ_Doing(rj_unit[i])
        set i = i + 1
    endloop
    return s
endfunction

function RJ_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not rj_on then
        return
    endif
    set rj_polls = rj_polls + 1
    if n == rj_last and ModuloInteger(rj_polls, 5) != 0 then
        return
    endif
    set rj_last = n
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
    call RJ_Row(s + " | " + RJ_At(rj_captain) + " |" + RJ_Units())
endfunction

function RJ_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 3 or u == rj_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function RJ_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = RJ_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 3 or not rj_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - rj_x)) + "," + I2S(R2I(GetOrderPointY() - rj_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set rj_captain = GetOrderTarget()
            set s = s + " at the captain at " + RJ_At(rj_captain)
        endif
    endif
    call RJ_Row(s)
endfunction

function RJ_Tell takes integer command, string name returns nothing
    call RJ_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function RJ_Put takes integer i, real x, real y returns nothing
    call SetUnitPosition(rj_unit[i], rj_x + x, rj_y + y)
    call RJ_Row("member " + I2S(i) + " is put at " + RJ_At(rj_unit[i]))
endfunction

function RJ_Block takes real x, real y returns nothing
    set rj_walls = rj_walls + 1
    set rj_wall[rj_walls] = CreateDestructable('YTpb', rj_x + x, rj_y + y, 270.0, 1.0, 0)
endfunction

// Path blockers of 64 a side round (x,y), the middle of one, with room for a Footman between them.
function RJ_Wall takes real x, real y returns nothing
    local integer i = -2
    loop
        exitwhen i > 2
        call RJ_Block(x + 64.0 * I2R(i), y - 128.0)
        call RJ_Block(x + 64.0 * I2R(i), y + 128.0)
        if i > -2 and i < 2 then
            call RJ_Block(x - 128.0, y + 64.0 * I2R(i))
            call RJ_Block(x + 128.0, y + 64.0 * I2R(i))
        endif
        set i = i + 1
    endloop
    call RJ_Put(1, x, y)
endfunction

function RJ_Unwall takes nothing returns nothing
    loop
        exitwhen rj_walls == 0
        call RemoveDestructable(rj_wall[rj_walls])
        set rj_wall[rj_walls] = null
        set rj_walls = rj_walls - 1
    endloop
endfunction

function RJ_Foe takes real x, real y returns nothing
    set rj_foe = CreateUnit(Player(0), 'hfoo', rj_x + x, rj_y + y, 0.0)
    call PauseUnit(rj_foe, true)
    call RJ_Row("an enemy at " + RJ_At(rj_foe))
endfunction

function RJ_Send takes integer i, real x returns nothing
    call RJ_Foe(x, 250.0)
    call RJ_Put(i, x - 60.0, 250.0)
    call IssueTargetOrder(rj_unit[i], "attack", rj_foe)
endfunction

function RJ_Slow takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > 3
        call SetUnitMoveSpeed(rj_unit[i], 150.0)
        set i = i + 1
    endloop
    call RJ_Row("the enemy is killed")
    call KillUnit(rj_foe)
endfunction

function RJ_Make takes nothing returns nothing
    local integer i = 1
    local real x = -600.0
    if rj_scene == 6 then
        set x = -800.0
    endif
    loop
        exitwhen i > 3
        set rj_unit[i] = CreateUnit(Player(1), 'hfoo', rj_x + x, rj_y + 122.0 + 64.0 * I2R(i), 180.0)
        if i == 1 and (rj_scene == 8 or rj_scene == 10) then
            call RemoveUnit(rj_unit[1])
            if rj_scene == 8 then
                set rj_unit[1] = CreateUnit(Player(1), 'hmtm', rj_x + x, rj_y + 186.0, 180.0)
            else
                set rj_unit[1] = CreateUnit(Player(1), 'Hpal', rj_x + x, rj_y + 186.0, 180.0)
            endif
        endif
        set i = i + 1
    endloop
    loop
        exitwhen i > 12 or rj_scene != 5
        call CreateUnit(Player(1), 'hfoo', rj_x + x - 64.0 * I2R((i - 1) / 3), rj_y + 186.0 + 64.0 * I2R(ModuloInteger(i - 1, 3)), 180.0)
        set i = i + 1
    endloop
endfunction

// What the script is told half a second into the scene.
function RJ_Form takes nothing returns nothing
    if rj_scene == 5 then
        call RJ_Tell(8, "InitAssault, AddAssault for twelve")
    elseif rj_scene == 6 then
        call RJ_Tell(11, "InitAssault, AddAssault, CaptainAttack")
    elseif rj_scene == 8 then
        call RJ_Tell(9, "InitAssault, AddAssault with a Mortar Team")
    elseif rj_scene == 10 then
        call RJ_Tell(10, "InitAssault, AddAssault with a Paladin")
    else
        call RJ_Tell(1, "InitAssault, AddAssault")
    endif
endfunction

// Half seconds into the scene: when it ends.
function RJ_End takes nothing returns integer
    if rj_scene == 1 then
        return 60
    elseif rj_scene == 3 or rj_scene == 4 then
        return 80
    endif
    return 40
endfunction

function RJ_Event takes integer t returns nothing
    if t == 8 and rj_scene == 2 then
        call RJ_Put(1, -2000.0, 250.0)
        call RJ_Put(2, -2000.0, 330.0)
    elseif t == 14 and (rj_scene == 1 or rj_scene == 5 or rj_scene == 8 or rj_scene == 9) then
        call RJ_Put(1, -40.0, 250.0)
    elseif t == 14 and (rj_scene == 3 or rj_scene == 4) then
        call RJ_Wall(-352.0, 928.0)
    elseif t == 14 and rj_scene == 10 then
        call RJ_Row("member 1 is killed")
        call KillUnit(rj_unit[1])
    elseif t == 17 and rj_scene == 9 then
        call RJ_Row("member 1 is killed")
        call KillUnit(rj_unit[1])
    elseif t == 18 and rj_scene == 10 then
        call ReviveHero(rj_unit[1], rj_x - 300.0, rj_y + 250.0, false)
        call RJ_Row("member 1 is revived at " + RJ_At(rj_unit[1]))
    elseif t == 20 and rj_scene == 7 then
        call RJ_Send(1, -740.0)
    elseif t == 26 and rj_scene == 11 then
        call RJ_Slow()
    elseif t == 28 and rj_scene == 7 then
        call RJ_Send(2, -530.0)
    endif
endfunction

// Half seconds since the scene began. A march starts at 5.
function RJ_Step takes nothing returns nothing
    local integer t = rj_step
    set rj_step = rj_step + 1
    if t == 0 then
        set rj_from = TimerGetElapsed(rj_clock)
        set rj_on = true
        set rj_last = -1
        if rj_scene > 11 then
            set rj_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-regroup.txt")
            return
        endif
        call RJ_Make()
        if rj_scene == 7 then
            call RJ_Foe(-1700.0, 683.0)
        elseif rj_scene == 11 then
            call RJ_Foe(-2192.0, 720.0)
        elseif rj_scene == 1 or rj_scene == 4 then
            call CommandAI(Player(1), 6, 0)
        endif
    elseif t == RJ_End() then
        set rj_on = false
        call RJ_Clear(Player(1))
        call RJ_Clear(Player(0))
        call RJ_Unwall()
        call CommandAI(Player(1), 4, 0)
    elseif t == RJ_End() + 4 then
        set rj_scene = rj_scene + 1
        set rj_step = 0
    elseif t > RJ_End() then
        return
    elseif t == 1 then
        call RJ_Form()
    elseif t == 5 and rj_scene != 2 and rj_scene != 6 then
        call RJ_Tell(2, "CaptainAttack")
    elseif t == 15 and rj_scene == 0 then
        call RJ_Tell(5, "CaptainGoHome")
    else
        call RJ_Event(t)
    endif
endfunction

function RJ_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function RJ_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function RJ_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set rj_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set rj_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set rj_clock = CreateTimer()
    call TimerStart(rj_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call RJ_Clear(Player(0))
    call RJ_Clear(Player(1))
    call RJ_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', rj_x, rj_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function RJ_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-regroup.ai")
    call TimerStart(CreateTimer(), 3.0, false, function RJ_First)
endfunction
