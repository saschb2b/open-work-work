// Whom a unit under `AImove` (851988), the order of an attack captain's group, fights on its way (#2139, #1734). A
// computer's units walk 2300 west in four lanes, past an enemy that stands 700 down the lane:
//   scene 1, Footmen: a paused Footman in the lane; one 100 beside it; a Farm 130 beside it; a paused Footman 250 beside
//   scene 2, Footmen: a Footman in the lane that is told to attack the walker; a Rifleman 300 beside that is told to; a
//     paused Footman 700 beside whom a script lets hit the walker; an attack-move (`attack`) past a paused one 100 beside
//   scene 3: a Ghoul and a Farm 130 beside; a Rifleman and a paused Footman 300 beside; a `move` past a Footman that is
//     told to attack the walker; a Footman of a player's and a paused one 100 beside
// Rows: what a walker does when it changes (its order, whether it walks), its order events (o none, p point, t target),
// the targets it acquires, the first hit it takes and the first each enemy takes.
// Run with: python3 tools/oww.py parity aimove-enemies --timeout 300 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array am_unit
//     unit array am_foe
//     string array am_name
//     string array am_does
//     boolean array am_hurt
//     boolean array am_foehurt
//     real array am_px
//     real array am_py
//     timer am_clock = null
//     real am_x = 0.0
//     real am_y = 0.0
//     integer am_step = 0
//     integer am_scene = 0
// endglobals

function AM_Clear takes player p returns nothing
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

function AM_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(am_clock), 1, 1) + " " + s)
endfunction

function AM_Order takes integer id returns string
    if id == 0 then
        return "none"
    elseif id == 851988 then
        return "AImove"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function AM_Event takes nothing returns nothing
    local integer i = 0
    local string s = " gets o "
    loop
        exitwhen i == 4 or GetTriggerUnit() == am_unit[i]
        set i = i + 1
    endloop
    if i == 4 then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    call AM_Row(am_name[i] + s + AM_Order(GetIssuedOrderId()))
endfunction

function AM_Acquired takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        if GetTriggerUnit() == am_unit[i] then
            if GetEventTargetUnit() == am_foe[i] then
                call AM_Row(am_name[i] + " acquires its enemy")
            else
                call AM_Row(am_name[i] + " acquires another's enemy")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function AM_Poll takes nothing returns nothing
    local integer i = 0
    local string s
    loop
        exitwhen i == 4
        set s = AM_Order(GetUnitCurrentOrder(am_unit[i]))
        if RAbsBJ(GetUnitX(am_unit[i]) - am_px[i]) + RAbsBJ(GetUnitY(am_unit[i]) - am_py[i]) > 4.0 then
            set s = s + ", walks"
        else
            set s = s + ", stays"
        endif
        if s != am_does[i] then
            call AM_Row(am_name[i] + ": " + s + " at " + I2S(R2I((am_x - GetUnitX(am_unit[i])) / 20.0 + 0.5) * 20))
            set am_does[i] = s
        endif
        if not am_hurt[i] and GetUnitState(am_unit[i], UNIT_STATE_LIFE) < GetUnitState(am_unit[i], UNIT_STATE_MAX_LIFE) - 1.0 then
            set am_hurt[i] = true
            call AM_Row(am_name[i] + " is hit")
        endif
        if not am_foehurt[i] and GetUnitState(am_foe[i], UNIT_STATE_LIFE) < GetUnitState(am_foe[i], UNIT_STATE_MAX_LIFE) - 1.0 then
            set am_foehurt[i] = true
            call AM_Row(am_name[i] + "'s enemy is hit")
        endif
        set am_px[i] = GetUnitX(am_unit[i])
        set am_py[i] = GetUnitY(am_unit[i])
        set i = i + 1
    endloop
endfunction

// Walker i in its lane, and its enemy 700 down that lane, `off` south of it.
function AM_Pair takes integer i, string name, integer owner, integer id, integer foe, real off returns nothing
    local trigger t = CreateTrigger()
    set am_name[i] = name
    set am_unit[i] = CreateUnit(Player(owner), id, am_x - 200.0, am_y + 380.0 - 260.0 * i, 180.0)
    set am_foe[i] = CreateUnit(Player(1 - owner), foe, am_x - 900.0, am_y + 380.0 - 260.0 * i - off, 0.0)
    call SetUnitState(am_unit[i], UNIT_STATE_LIFE, 5000.0)
    call SetUnitAcquireRange(am_foe[i], 0.0)
    call PauseUnit(am_foe[i], true)
    set am_does[i] = ""
    set am_hurt[i] = false
    set am_foehurt[i] = false
    set am_px[i] = GetUnitX(am_unit[i])
    set am_py[i] = GetUnitY(am_unit[i])
    call TriggerRegisterUnitEvent(t, am_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function AM_Acquired)
endfunction

function AM_Fights takes integer i returns nothing
    call PauseUnit(am_foe[i], false)
    call IssueTargetOrder(am_foe[i], "attack", am_unit[i])
endfunction

function AM_Begin takes integer scene returns nothing
    call AM_Clear(Player(0))
    call AM_Clear(Player(1))
    set am_scene = scene
    set am_step = 0
    call AM_Row("scene " + I2S(scene))
    if scene == 1 then
        call AM_Pair(0, "in the way", 1, 'hfoo', 'hfoo', 0.0)
        call AM_Pair(1, "100 beside", 1, 'hfoo', 'hfoo', 100.0)
        call AM_Pair(2, "Farm beside", 1, 'hfoo', 'hhou', 130.0)
        call AM_Pair(3, "250 beside", 1, 'hfoo', 'hfoo', 250.0)
    elseif scene == 2 then
        call AM_Pair(0, "struck", 1, 'hfoo', 'hfoo', 0.0)
        call AM_Pair(1, "shot", 1, 'hfoo', 'hrif', -300.0)
        call AM_Pair(2, "hit by script", 1, 'hfoo', 'hfoo', 700.0)
        call AM_Pair(3, "attack-move", 1, 'hfoo', 'hfoo', 100.0)
    else
        call AM_Pair(0, "Ghoul", 1, 'ugho', 'hhou', 130.0)
        call AM_Pair(1, "Rifleman", 1, 'hrif', 'hfoo', -300.0)
        call AM_Pair(2, "move", 1, 'hfoo', 'hfoo', 0.0)
        call AM_Pair(3, "a player's", 0, 'hfoo', 'hfoo', 100.0)
    endif
endfunction

// Quarter seconds.
function AM_Step takes nothing returns nothing
    local integer i = 0
    set am_step = am_step + 1
    if am_step == 4 then
        loop
            exitwhen i == 4
            if am_scene == 2 and i == 3 then
                call IssuePointOrder(am_unit[i], "attack", am_x - 2500.0, GetUnitY(am_unit[i]))
            elseif am_scene == 3 and i == 2 then
                call IssuePointOrder(am_unit[i], "move", am_x - 2500.0, GetUnitY(am_unit[i]))
            else
                call IssuePointOrderById(am_unit[i], 851988, am_x - 2500.0, GetUnitY(am_unit[i]))
            endif
            set i = i + 1
        endloop
    elseif am_step == 6 then
        if am_scene == 2 then
            call AM_Fights(0)
            call AM_Fights(1)
        elseif am_scene == 3 then
            call AM_Fights(2)
        endif
    elseif am_step == 10 and am_scene == 2 then
        call UnitDamageTarget(am_foe[2], am_unit[2], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    elseif am_step == 56 then
        if am_scene < 3 then
            call AM_Begin(am_scene + 1)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("aimove-enemies.txt")
        endif
    endif
endfunction

function AM_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer p = 0
    loop
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set p = p + 1
        exitwhen p == 2
    endloop
    call TriggerAddAction(t, function AM_Event)
    call AM_Begin(1)
    call TimerStart(CreateTimer(), 0.25, true, function AM_Step)
    call TimerStart(CreateTimer(), 0.1, true, function AM_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set am_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set am_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set am_clock = CreateTimer()
    call TimerStart(am_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call AM_Clear(Player(0))
    call AM_Clear(Player(1))
    call AM_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TimerStart(CreateTimer(), 3.0, false, function AM_First)
endfunction
