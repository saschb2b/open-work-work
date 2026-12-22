// How a creep runs from an enemy it cannot hit back and when it comes home (#2139). A Gnoll stands with another 200
// south of it. An enemy of player 1 hits it once by a script, paused 300 east of it, or strikes for itself:
//   1  an invulnerable Footman, one hit        5  an invulnerable Footman strikes and follows for 20 s
//   2  a Gryphon Rider, one hit                6  a Gryphon Rider strikes for 20 s
//   3  an invulnerable Rifleman, one hit       7  an invulnerable Footman, one hit on a Gnoll Poacher
//   4  an invulnerable Footman, one hit, and is removed 1 s later
//   8  an invulnerable Footman, one hit on a player 1 Footman of a computer: slot 1 is one, the enemy is player 0's
//   9  an invulnerable Footman 1000 west, one hit    11  a Footman that can be hurt, 1000 west, one hit
//   10 the same by day
// Scenes 1 to 5, 9 and 11 are at midnight, when the Gnolls sleep and would see 800 far, the others at noon (1400). The
// hit comes 1 s into a scene of 8 s, 25 s in 1, 5 and 6. Rows for the two: the order each reads and whether it walks when
// that changes, with its place from its post, each order event (o none, p point, t target) and whom it acquires.
// Run with: python3 tools/oww.py parity creep-flee --timeout 600 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit cl_foe = null
//     unit array cl_unit
//     string array cl_name
//     string array cl_does
//     real array cl_px
//     real array cl_py
//     timer cl_clock = null
//     real cl_x = 0.0
//     real cl_y = 0.0
//     real cl_from = 0.0
//     integer cl_step = 0
//     integer cl_scene = 0
// endglobals

function CL_Clear takes player p returns nothing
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

function CL_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cl_scene) + " " + R2SW(TimerGetElapsed(cl_clock) - cl_from, 1, 1) + " " + s)
endfunction

function CL_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function CL_Who takes unit u returns integer
    if u == cl_unit[0] then
        return 0
    elseif u == cl_unit[1] then
        return 1
    endif
    return 2
endfunction

// From where it was made.
function CL_Place takes integer i returns string
    return I2S(R2I(GetUnitX(cl_unit[i]) - cl_x)) + "," + I2S(R2I(GetUnitY(cl_unit[i]) - cl_y + 200.0 * i))
endfunction

function CL_Event takes nothing returns nothing
    local integer i = CL_Who(GetTriggerUnit())
    local string s = " gets o "
    if i == 2 then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    set s = cl_name[i] + s + CL_Order(GetIssuedOrderId())
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - cl_x)) + "," + I2S(R2I(GetOrderPointY() - cl_y + 200.0 * i))
    endif
    call CL_Row(s)
endfunction

function CL_Acquired takes nothing returns nothing
    call CL_Row(cl_name[CL_Who(GetTriggerUnit())] + " acquires " + GetUnitName(GetEventTargetUnit()))
endfunction

function CL_Poll takes nothing returns nothing
    local integer i = 0
    local string s
    loop
        exitwhen i == 2
        set s = CL_Order(GetUnitCurrentOrder(cl_unit[i]))
        if RAbsBJ(GetUnitX(cl_unit[i]) - cl_px[i]) + RAbsBJ(GetUnitY(cl_unit[i]) - cl_py[i]) > 4.0 then
            set s = s + ", walks"
        else
            set s = s + ", stays"
        endif
        if s != cl_does[i] then
            call CL_Row(cl_name[i] + ": " + s + " at " + CL_Place(i))
            set cl_does[i] = s
        endif
        set cl_px[i] = GetUnitX(cl_unit[i])
        set cl_py[i] = GetUnitY(cl_unit[i])
        set i = i + 1
    endloop
endfunction

function CL_Unit takes integer i, string name returns nothing
    local trigger t = CreateTrigger()
    local player p = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local integer id = 'ngno'
    if cl_scene == 7 then
        set id = 'ngna'
    elseif cl_scene == 8 then
        set p = Player(1)
        set id = 'hfoo'
    endif
    set cl_unit[i] = CreateUnit(p, id, cl_x, cl_y - 200.0 * i, 0.0)
    set cl_name[i] = name
    set cl_does[i] = ""
    set cl_px[i] = GetUnitX(cl_unit[i])
    set cl_py[i] = GetUnitY(cl_unit[i])
    // Nobody looks for the ones that can be hurt: only the hit counts.
    call SetUnitAcquireRange(cl_unit[i], 60.0)
    call TriggerRegisterUnitEvent(t, cl_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function CL_Acquired)
endfunction

function CL_Begin takes integer scene returns nothing
    local integer id = 'hfoo'
    local real x = cl_x + 300.0
    if scene <= 5 or scene == 9 or scene == 11 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    else
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    endif
    if scene >= 9 then
        set x = cl_x - 1000.0
    endif
    call CL_Clear(Player(0))
    call CL_Clear(Player(1))
    call CL_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set cl_scene = scene
    set cl_step = 0
    set cl_from = TimerGetElapsed(cl_clock)
    call CL_Unit(0, "hit one")
    call CL_Unit(1, "neighbour")
    if scene == 2 or scene == 6 then
        set id = 'hgry'
    elseif scene == 3 then
        set id = 'hrif'
    endif
    set cl_foe = CreateUnit(Player(0), id, x, cl_y, 180.0)
    call SetUnitAcquireRange(cl_foe, 0.0)
    if id != 'hgry' and scene != 11 then
        call SetUnitInvulnerable(cl_foe, true)
    endif
    call PauseUnit(cl_foe, true)
endfunction

// In half seconds.
function CL_Length takes nothing returns integer
    if cl_scene == 1 or cl_scene == 5 or cl_scene == 6 then
        return 50
    endif
    return 16
endfunction

function CL_Step takes nothing returns nothing
    set cl_step = cl_step + 1
    if cl_step == 2 and (cl_scene == 5 or cl_scene == 6) then
        call CL_Row("told to attack")
        call PauseUnit(cl_foe, false)
        call IssueTargetOrder(cl_foe, "attack", cl_unit[0])
    elseif cl_step == 2 then
        call CL_Row("hit")
        call UnitDamageTarget(cl_foe, cl_unit[0], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    elseif cl_step == 4 and cl_scene == 4 then
        call CL_Row("the enemy is removed")
        call RemoveUnit(cl_foe)
    elseif cl_step == CL_Length() then
        if cl_scene < 11 then
            call CL_Begin(cl_scene + 1)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("creep-flee.txt")
        endif
    endif
endfunction

function CL_Orders takes player p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CL_Event)
endfunction

function CL_First takes nothing returns nothing
    call CL_Orders(Player(1))
    call CL_Orders(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CL_Begin(1)
    call TimerStart(CreateTimer(), 0.5, true, function CL_Step)
    call TimerStart(CreateTimer(), 0.1, true, function CL_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set cl_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cl_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cl_clock = CreateTimer()
    call TimerStart(cl_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CL_Clear(Player(0))
    call CL_Clear(Player(1))
    call CL_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TimerStart(CreateTimer(), 3.0, false, function CL_First)
endfunction
