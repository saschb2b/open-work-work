// What an idle unit that is held where it is does about a hit (#2139): under a net (scene 1), Entangling Roots (2), Purge
// (3), and free (4). A Peasant and a Footman hit by a Footman beside them, and a Peasant, a Footman and a Rifleman hit by
// a Rifleman 380 away.
// The hold comes 1 s into the scene, the attackers get their order 2 s later and stand still, in sight, from 7 s on. A row
// is written when what a unit does changes (its order, whether it walks or is held, its life), and for each order event of
// theirs (o none, p point, t target).
// Run with: python3 tools/oww.py parity net-hit --timeout 300 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array nh_unit
//     unit array nh_cast
//     unit array nh_foe
//     string array nh_name
//     string array nh_does
//     real array nh_px
//     real array nh_py
//     timer nh_clock = null
//     real nh_x = 0.0
//     real nh_y = 0.0
//     integer nh_step = 0
//     integer nh_scene = 0
//     integer nh_n = 0
// endglobals

function NH_Clear takes player p returns nothing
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

function NH_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(nh_clock), 1, 1) + " " + s)
endfunction

function NH_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function NH_Event takes nothing returns nothing
    local integer i = 1
    local string s = " gets o "
    loop
        exitwhen i > nh_n or GetTriggerUnit() == nh_unit[i]
        set i = i + 1
    endloop
    if i > nh_n then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    call NH_Row(nh_name[i] + s + NH_Order(GetIssuedOrderId()))
endfunction

function NH_Does takes integer i returns string
    local string s = NH_Order(GetUnitCurrentOrder(nh_unit[i]))
    if RAbsBJ(GetUnitX(nh_unit[i]) - nh_px[i]) + RAbsBJ(GetUnitY(nh_unit[i]) - nh_py[i]) > 4.0 then
        set s = s + ", walks"
    else
        set s = s + ", stays"
    endif
    if GetUnitAbilityLevel(nh_unit[i], 'Beng') > 0 or GetUnitAbilityLevel(nh_unit[i], 'BEer') > 0 or GetUnitAbilityLevel(nh_unit[i], 'Bprg') > 0 then
        set s = s + ", held"
    endif
    return s
endfunction

function NH_Poll takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > nh_n
        set s = NH_Does(i)
        if s != nh_does[i] then
            call NH_Row(nh_name[i] + ": " + s)
            set nh_does[i] = s
        endif
        set nh_px[i] = GetUnitX(nh_unit[i])
        set nh_py[i] = GetUnitY(nh_unit[i])
        set i = i + 1
    endloop
endfunction

function NH_Lane takes integer i returns real
    return nh_y + 800.0 - 260.0 * i
endfunction

function NH_Unit takes integer id, integer foe, real off, string name returns nothing
    local integer caster = 'orai'
    local integer i = nh_n + 1
    if nh_scene == 2 then
        set caster = 'Ekee'
    elseif nh_scene == 3 then
        set caster = 'oshm'
    endif
    set nh_n = i
    set nh_name[i] = name
    set nh_unit[i] = CreateUnit(Player(0), id, nh_x - 300.0, NH_Lane(i), 180.0)
    set nh_foe[i] = CreateUnit(Player(1), foe, nh_x - 300.0 - off, NH_Lane(i), 0.0)
    set nh_cast[i] = CreateUnit(Player(1), caster, nh_x - 100.0, NH_Lane(i), 180.0)
    call SetUnitAcquireRange(nh_unit[i], 0.0)
    call SetUnitAcquireRange(nh_foe[i], 0.0)
    call SetUnitAcquireRange(nh_cast[i], 0.0)
    call SelectHeroSkill(nh_cast[i], 'AEer')
    call SetUnitState(nh_cast[i], UNIT_STATE_MANA, 500.0)
    call PauseUnit(nh_cast[i], true)
    call PauseUnit(nh_foe[i], true)
    call SetUnitInvulnerable(nh_cast[i], true)
    set nh_px[i] = GetUnitX(nh_unit[i])
    set nh_py[i] = GetUnitY(nh_unit[i])
endfunction

function NH_Begin takes integer scene returns nothing
    call NH_Clear(Player(0))
    call NH_Clear(Player(1))
    set nh_scene = scene
    set nh_step = 0
    set nh_n = 0
    call NH_Row("scene " + I2S(scene))
    call NH_Unit('hpea', 'hfoo', 90.0, "near Peasant")
    call NH_Unit('hpea', 'hrif', 380.0, "shot Peasant")
    call NH_Unit('hfoo', 'hfoo', 90.0, "near Footman")
    call NH_Unit('hfoo', 'hrif', 380.0, "shot Footman")
    call NH_Unit('hrif', 'hrif', 380.0, "shot Rifleman")
endfunction

function NH_Lives takes nothing returns nothing
    local integer i = 1
    local string s = "lives"
    loop
        exitwhen i > nh_n
        set s = s + " " + I2S(R2I(GetUnitState(nh_unit[i], UNIT_STATE_LIFE))) + "/" + I2S(R2I(GetUnitState(nh_foe[i], UNIT_STATE_LIFE)))
        set i = i + 1
    endloop
    call NH_Row(s)
endfunction

// Quarter seconds. The casters are gone before the first hit.
function NH_Step takes nothing returns nothing
    local integer i = 1
    local string order = "ensnare"
    local integer last = 72
    if nh_scene == 2 then
        set order = "entanglingroots"
    elseif nh_scene == 3 then
        set order = "purge"
    elseif nh_scene == 4 then
        set last = 48
    endif
    set nh_step = nh_step + 1
    loop
        exitwhen i > nh_n
        if nh_step == 4 and nh_scene < 4 then
            call PauseUnit(nh_cast[i], false)
            if not IssueTargetOrder(nh_cast[i], order, nh_unit[i]) then
                call NH_Row(nh_name[i] + ": " + order + " refused")
            endif
        elseif nh_step == 10 then
            call RemoveUnit(nh_cast[i])
        elseif nh_step == 12 then
            call PauseUnit(nh_foe[i], false)
            call IssueTargetOrder(nh_foe[i], "attack", nh_unit[i])
        elseif nh_step == 28 then
            call PauseUnit(nh_foe[i], true)
        endif
        set i = i + 1
    endloop
    if ModuloInteger(nh_step, 2) == 0 and nh_step > 11 then
        call NH_Lives()
    endif
    if nh_step == last then
        if nh_scene < 4 then
            call NH_Begin(nh_scene + 1)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("net-hit.txt")
        endif
    endif
endfunction

function NH_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NH_Event)
    call NH_Begin(1)
    call TimerStart(CreateTimer(), 0.25, true, function NH_Step)
    call TimerStart(CreateTimer(), 0.1, true, function NH_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    set nh_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set nh_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set nh_clock = CreateTimer()
    call TimerStart(nh_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call NH_Clear(Player(0))
    call NH_Clear(Player(1))
    call NH_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    call TimerStart(CreateTimer(), 3.0, false, function NH_First)
endfunction
