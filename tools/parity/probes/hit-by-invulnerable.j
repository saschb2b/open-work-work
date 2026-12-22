// What a unit does about a hit by an enemy it cannot hurt (#2139). An idle unit stands with an idle neighbour 200 south
// of it, and an enemy hits it 1 s into a scene of 5 s:
//   1 to 3    a script's hit of 10 for a paused invulnerable Footman 300 east: at a Footman, a Rifleman, a Peasant
//   4 to 6    the same three, hit for one that can be hurt
//   7, 8      an invulnerable Footman 100 east is told to attack: a Footman, a Peasant
//   9         a Paladin 100 east under his Divine Shield is told to attack a Footman
//   10 to 12  a creep, a Gnoll beside another: hit as in 1, as in 4, struck as in 7
//   13        the Footman is on an attack-move to a point 800 north, hit as in 1
//   14        the Footman was told to attack a paused Footman 100 west, hit as in 1
//   15        the Footman is on Hold Position, struck as in 7
// Rows: what the unit and its neighbour do when it changes, their order events (o none, p point, t target) and the
// targets they acquire, and the first loss of life of each.
// Run with: python3 tools/oww.py parity hit-by-invulnerable --timeout 300 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit hi_foe = null
//     unit hi_other = null
//     unit array hi_unit
//     string array hi_name
//     string array hi_does
//     boolean array hi_hurt
//     real array hi_px
//     real array hi_py
//     timer hi_clock = null
//     real hi_x = 0.0
//     real hi_y = 0.0
//     integer hi_step = 0
//     integer hi_scene = 0
// endglobals

function HI_Clear takes player p returns nothing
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

function HI_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(hi_clock), 1, 1) + " " + s)
endfunction

function HI_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function HI_Who takes unit u returns integer
    if u == hi_unit[0] then
        return 0
    elseif u == hi_unit[1] then
        return 1
    endif
    return 2
endfunction

function HI_Event takes nothing returns nothing
    local integer i = HI_Who(GetTriggerUnit())
    local string s = " gets o "
    if i == 2 then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    call HI_Row(hi_name[i] + s + HI_Order(GetIssuedOrderId()))
endfunction

function HI_Acquired takes nothing returns nothing
    call HI_Row(hi_name[HI_Who(GetTriggerUnit())] + " acquires " + GetUnitName(GetEventTargetUnit()))
endfunction

function HI_Poll takes nothing returns nothing
    local integer i = 0
    local string s
    loop
        exitwhen i == 2
        set s = HI_Order(GetUnitCurrentOrder(hi_unit[i]))
        if RAbsBJ(GetUnitX(hi_unit[i]) - hi_px[i]) + RAbsBJ(GetUnitY(hi_unit[i]) - hi_py[i]) > 4.0 then
            set s = s + ", walks"
        else
            set s = s + ", stays"
        endif
        if s != hi_does[i] then
            call HI_Row(hi_name[i] + ": " + s)
            set hi_does[i] = s
        endif
        if not hi_hurt[i] and GetUnitState(hi_unit[i], UNIT_STATE_LIFE) < GetUnitState(hi_unit[i], UNIT_STATE_MAX_LIFE) - 1.0 then
            set hi_hurt[i] = true
            call HI_Row(hi_name[i] + " is hurt")
        endif
        set hi_px[i] = GetUnitX(hi_unit[i])
        set hi_py[i] = GetUnitY(hi_unit[i])
        set i = i + 1
    endloop
endfunction

function HI_Creeps takes nothing returns boolean
    return hi_scene >= 10 and hi_scene <= 12
endfunction

// Scenes in which the enemy strikes for itself. In the others it is paused and a script hits for it.
function HI_Strikes takes nothing returns boolean
    return (hi_scene >= 7 and hi_scene <= 9) or hi_scene == 12 or hi_scene == 15
endfunction

function HI_Unit takes integer i, integer id, real y, string name returns nothing
    local trigger t = CreateTrigger()
    local player p = Player(0)
    if HI_Creeps() then
        set p = Player(PLAYER_NEUTRAL_AGGRESSIVE)
        set id = 'ngno'
    endif
    set hi_unit[i] = CreateUnit(p, id, hi_x, hi_y + y, 0.0)
    set hi_name[i] = name
    set hi_does[i] = ""
    set hi_hurt[i] = false
    set hi_px[i] = GetUnitX(hi_unit[i])
    set hi_py[i] = GetUnitY(hi_unit[i])
    // Nobody looks for the ones that can be hurt: only the hit counts.
    call SetUnitAcquireRange(hi_unit[i], 60.0)
    call TriggerRegisterUnitEvent(t, hi_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function HI_Acquired)
endfunction

function HI_Type takes nothing returns integer
    if hi_scene == 2 or hi_scene == 5 then
        return 'hrif'
    elseif hi_scene == 3 or hi_scene == 6 or hi_scene == 8 then
        return 'hpea'
    endif
    return 'hfoo'
endfunction

function HI_Begin takes integer scene returns nothing
    local integer id = 'hfoo'
    local real off = 300.0
    call HI_Clear(Player(0))
    call HI_Clear(Player(1))
    call HI_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set hi_scene = scene
    set hi_step = 0
    call HI_Row("scene " + I2S(scene))
    call HI_Unit(0, HI_Type(), 0.0, "unit")
    call HI_Unit(1, 'hfoo', -200.0, "neighbour")
    if HI_Strikes() then
        set off = 100.0
    endif
    if scene == 9 then
        set id = 'Hpal'
    endif
    set hi_foe = CreateUnit(Player(1), id, hi_x + off, hi_y, 180.0)
    call SetUnitAcquireRange(hi_foe, 0.0)
    if scene == 9 then
        call SelectHeroSkill(hi_foe, 'AHds')
        call SetUnitState(hi_foe, UNIT_STATE_MANA, 500.0)
        call IssueImmediateOrder(hi_foe, "divineshield")
    elseif not (scene >= 4 and scene <= 6) and scene != 11 then
        call SetUnitInvulnerable(hi_foe, true)
    endif
    if not HI_Strikes() then
        call PauseUnit(hi_foe, true)
    endif
    if scene == 14 then
        set hi_other = CreateUnit(Player(1), 'hfoo', hi_x - 100.0, hi_y, 0.0)
        call PauseUnit(hi_other, true)
    endif
endfunction

function HI_Told takes nothing returns nothing
    if hi_scene == 13 then
        call IssuePointOrder(hi_unit[0], "attack", hi_x, hi_y + 800.0)
    elseif hi_scene == 14 then
        call IssueTargetOrder(hi_unit[0], "attack", hi_other)
    elseif hi_scene == 15 then
        call IssueImmediateOrder(hi_unit[0], "holdposition")
    endif
endfunction

function HI_Step takes nothing returns nothing
    set hi_step = hi_step + 1
    if hi_step == 1 then
        call HI_Told()
    elseif hi_step == 2 then
        if HI_Strikes() then
            call HI_Row("told to attack")
            call IssueTargetOrder(hi_foe, "attack", hi_unit[0])
        else
            call HI_Row("hit")
            call UnitDamageTarget(hi_foe, hi_unit[0], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        endif
    elseif hi_step == 10 then
        if hi_scene < 15 then
            call HI_Begin(hi_scene + 1)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("hit-by-invulnerable.txt")
        endif
    endif
endfunction

function HI_Orders takes player p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function HI_Event)
endfunction

function HI_First takes nothing returns nothing
    call HI_Orders(Player(0))
    call HI_Orders(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call HI_Begin(1)
    call TimerStart(CreateTimer(), 0.5, true, function HI_Step)
    call TimerStart(CreateTimer(), 0.1, true, function HI_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set hi_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set hi_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set hi_clock = CreateTimer()
    call TimerStart(hi_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call HI_Clear(Player(0))
    call HI_Clear(Player(1))
    call HI_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TimerStart(CreateTimer(), 3.0, false, function HI_First)
endfunction
