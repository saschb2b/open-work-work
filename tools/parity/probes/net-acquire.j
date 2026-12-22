// Which enemies a unit goes for while it is held where it is (#2139): under a net (scenes 1 to 6), Entangling Roots (7 to
// 12), in the pause of a Purge (13 to 18) and free (19 to 21). The six scenes of a hold, west of the unit, which keeps
// its own acquisition range but in the fifth:
//   an idle Footman and a still Footman 320 away; one and a Rifleman there that shoots at it; an idle Rifleman (range
//   400) and a still Footman 550 away; an idle Footman whose caster stays 320 away; a Footman that is on its way to a
//   still Footman 700 away which it took on itself; one a script ordered to attack that one.
// The hold is ordered 0.5 s into the scene and the caster leaves at 1.75 s, but in the fourth. The far enemy of the first
// three comes at 2 s, and from 3.25 s to 6 s a second one stands 90 east. The shooter stops at 5 s. Rows: what the unit
// does when it changes, its order events (o none, p point, t target), the targets it acquires, and whom it hits when
// that changes.
// Run with: python3 tools/oww.py parity net-acquire --timeout 500 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit na_unit = null
//     unit na_cast = null
//     unit na_far = null
//     unit na_near = null
//     string na_does = ""
//     string na_hits = ""
//     real na_farlife = 0.0
//     real na_nearlife = 0.0
//     real na_px = 0.0
//     real na_py = 0.0
//     timer na_clock = null
//     real na_x = 0.0
//     real na_y = 0.0
//     integer na_step = 0
//     integer na_scene = 0
// endglobals

function NA_Clear takes player p returns nothing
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

function NA_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(na_clock), 1, 1) + " " + s)
endfunction

function NA_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function NA_Who takes unit u returns string
    if u == null then
        return "nobody"
    elseif u == na_cast then
        return "caster"
    elseif u == na_near then
        return "near"
    endif
    return "far"
endfunction

function NA_Event takes nothing returns nothing
    local string s = "gets o "
    if GetTriggerUnit() != na_unit then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "gets t "
    endif
    call NA_Row(s + NA_Order(GetIssuedOrderId()))
endfunction

function NA_Acquired takes nothing returns nothing
    call NA_Row("acquires " + NA_Who(GetEventTargetUnit()))
endfunction

function NA_Poll takes nothing returns nothing
    local string s = NA_Order(GetUnitCurrentOrder(na_unit))
    if RAbsBJ(GetUnitX(na_unit) - na_px) + RAbsBJ(GetUnitY(na_unit) - na_py) > 4.0 then
        set s = s + ", walks"
    else
        set s = s + ", stays"
    endif
    if GetUnitAbilityLevel(na_unit, 'Beng') > 0 or GetUnitAbilityLevel(na_unit, 'BEer') > 0 or GetUnitAbilityLevel(na_unit, 'Bprg') > 0 then
        set s = s + ", held"
    endif
    if s != na_does then
        call NA_Row(s)
        set na_does = s
    endif
    if na_far != null and GetUnitState(na_far, UNIT_STATE_LIFE) < na_farlife - 1.0 and na_hits != "far" then
        set na_hits = "far"
        call NA_Row("hits far")
    endif
    if na_near != null and GetUnitState(na_near, UNIT_STATE_LIFE) < na_nearlife - 1.0 and na_hits != "near" then
        set na_hits = "near"
        call NA_Row("hits near")
    endif
    set na_farlife = GetUnitState(na_far, UNIT_STATE_LIFE)
    set na_nearlife = GetUnitState(na_near, UNIT_STATE_LIFE)
    set na_px = GetUnitX(na_unit)
    set na_py = GetUnitY(na_unit)
endfunction

function NA_Hold takes nothing returns integer
    return (na_scene - 1) / 6
endfunction

function NA_Kind takes nothing returns integer
    return ModuloInteger(na_scene - 1, 6)
endfunction

function NA_Foe takes integer id, real off returns unit
    local unit u = CreateUnit(Player(1), id, GetUnitX(na_unit) + off, GetUnitY(na_unit), 0.0)
    call SetUnitAcquireRange(u, 0.0)
    call PauseUnit(u, true)
    return u
endfunction

function NA_Caster takes nothing returns nothing
    local integer id = 'orai'
    if NA_Hold() == 1 then
        set id = 'Ekee'
    elseif NA_Hold() == 2 then
        set id = 'oshm'
    endif
    if NA_Kind() == 3 then
        set na_cast = CreateUnit(Player(1), id, na_x - 520.0, na_y, 0.0)
    else
        set na_cast = CreateUnit(Player(1), id, na_x, na_y + 100.0, 180.0)
        call SetUnitInvulnerable(na_cast, true)
    endif
    call SetUnitAcquireRange(na_cast, 0.0)
    call SelectHeroSkill(na_cast, 'AEer')
    call SetUnitState(na_cast, UNIT_STATE_MANA, 500.0)
    call PauseUnit(na_cast, true)
endfunction

function NA_Begin takes integer scene returns nothing
    local trigger t = CreateTrigger()
    local integer id = 'hfoo'
    call NA_Clear(Player(0))
    call NA_Clear(Player(1))
    set na_far = null
    set na_near = null
    set na_scene = scene
    set na_step = 0
    set na_hits = ""
    call NA_Row("scene " + I2S(scene))
    if NA_Kind() == 2 then
        set id = 'hrif'
    endif
    set na_unit = CreateUnit(Player(0), id, na_x - 200.0, na_y, 180.0)
    call SetUnitState(na_unit, UNIT_STATE_LIFE, 5000.0)
    call TriggerRegisterUnitEvent(t, na_unit, EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function NA_Acquired)
    call NA_Caster()
    if NA_Kind() > 3 then
        set na_far = NA_Foe('hfoo', -700.0)
        if NA_Kind() == 4 then
            call SetUnitAcquireRange(na_unit, 800.0)
        else
            call IssueTargetOrder(na_unit, "attack", na_far)
        endif
    endif
    set na_px = GetUnitX(na_unit)
    set na_py = GetUnitY(na_unit)
endfunction

// Quarter seconds.
function NA_Step takes nothing returns nothing
    local string order = "ensnare"
    local integer last = 64
    if NA_Hold() == 1 then
        set order = "entanglingroots"
        set last = 52
    elseif NA_Hold() == 2 then
        set order = "purge"
        set last = 40
    elseif NA_Hold() == 3 then
        set last = 32
    endif
    set na_step = na_step + 1
    if na_step == 2 and NA_Hold() < 3 then
        call PauseUnit(na_cast, false)
        if not IssueTargetOrder(na_cast, order, na_unit) then
            call NA_Row(order + " refused")
        endif
    elseif na_step == 7 then
        if NA_Kind() == 3 then
            call PauseUnit(na_cast, true)
            set na_far = na_cast
        else
            call RemoveUnit(na_cast)
        endif
    elseif na_step == 8 and NA_Kind() < 3 then
        if NA_Kind() == 0 then
            set na_far = NA_Foe('hfoo', -320.0)
        elseif NA_Kind() == 1 then
            set na_far = NA_Foe('hrif', -320.0)
            call PauseUnit(na_far, false)
            call IssueTargetOrder(na_far, "attack", na_unit)
        else
            set na_far = NA_Foe('hfoo', -550.0)
        endif
        call NA_Row("far comes")
    elseif na_step == 13 then
        set na_near = NA_Foe('hfoo', 90.0)
        call NA_Row("near comes")
    elseif na_step == 20 then
        call PauseUnit(na_far, true)
    elseif na_step == 24 then
        call RemoveUnit(na_near)
        set na_near = null
        call NA_Row("near goes")
    endif
    if na_step == last then
        if na_scene < 21 then
            call NA_Begin(na_scene + 1)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("net-acquire.txt")
        endif
    endif
endfunction

function NA_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NA_Event)
    call NA_Begin(1)
    call TimerStart(CreateTimer(), 0.25, true, function NA_Step)
    call TimerStart(CreateTimer(), 0.1, true, function NA_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set na_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set na_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set na_clock = CreateTimer()
    call TimerStart(na_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call NA_Clear(Player(0))
    call NA_Clear(Player(1))
    call NA_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    call TimerStart(CreateTimer(), 3.0, false, function NA_First)
endfunction
