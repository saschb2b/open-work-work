// How far a unit under a net reaches (#2139): whom Ensnare's "Melee Attack Range" (DataC, 128) means, the netted unit
// or the fighters at a netted flyer.
//   scene 1  netted Footmen (range 90, collision 31); 2.5 s later a paused enemy Footman stands 147, 157, 167, 177,
//            187, 197 and 207 away
//   scene 2  netted shooters: a Rifleman, Gryphon Riders and a Wind Rider with a paused enemy Footman, and a Gryphon
//            Rider in a web
//   scene 3  free Footmen, 500 away from a netted and a webbed Gryphon Rider (collision 8), a netted Gyrocopter, a
//            netted Rifleman and a free Peasant (16 each) and a netted and a free Knight
// The net comes 1 s into the scene, `attack` by a script 3 s later: a unit that reaches its target takes the target order,
// a held one that does not takes a point order at its place. A row is written when what a unit does changes (its order,
// whether it walks or is held), for each order event of theirs, and every second for the targets' distances and lives.
// Run with: python3 tools/oww.py parity net-range --timeout 300 --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit array ng_unit
//     unit array ng_cast
//     unit array ng_foe
//     string array ng_spell
//     string array ng_name
//     string array ng_does
//     real array ng_off
//     real array ng_px
//     real array ng_py
//     timer ng_clock = null
//     real ng_x = 0.0
//     real ng_y = 0.0
//     integer ng_step = 0
//     integer ng_scene = 0
//     integer ng_n = 0
// endglobals

function NG_Clear takes player p returns nothing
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

function NG_Row takes string s returns nothing
    call Preload("PROBE " + R2SW(TimerGetElapsed(ng_clock), 1, 1) + " " + s)
endfunction

function NG_Order takes integer id returns string
    if id == 0 then
        return "none"
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        return I2S(id)
    endif
    return OrderId2String(id)
endfunction

function NG_Event takes nothing returns nothing
    local integer i = 1
    local string s = " gets o "
    loop
        exitwhen i > ng_n or GetTriggerUnit() == ng_unit[i]
        set i = i + 1
    endloop
    if i > ng_n then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " gets p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " gets t "
    endif
    call NG_Row(ng_name[i] + s + NG_Order(GetIssuedOrderId()))
endfunction

function NG_Does takes integer i returns string
    local string s = NG_Order(GetUnitCurrentOrder(ng_unit[i]))
    if RAbsBJ(GetUnitX(ng_unit[i]) - ng_px[i]) + RAbsBJ(GetUnitY(ng_unit[i]) - ng_py[i]) > 4.0 then
        set s = s + ", walks"
    else
        set s = s + ", stays"
    endif
    if GetUnitAbilityLevel(ng_unit[i], 'Beng') > 0 or GetUnitAbilityLevel(ng_unit[i], 'Bena') > 0 or GetUnitAbilityLevel(ng_unit[i], 'Bwea') > 0 then
        set s = s + ", held"
    endif
    return s
endfunction

function NG_Poll takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > ng_n
        set s = NG_Does(i)
        if s != ng_does[i] then
            call NG_Row(ng_name[i] + ": " + s)
            set ng_does[i] = s
        endif
        set ng_px[i] = GetUnitX(ng_unit[i])
        set ng_py[i] = GetUnitY(ng_unit[i])
        set i = i + 1
    endloop
endfunction

function NG_Lane takes integer i returns real
    return ng_y + 800.0 - 240.0 * i
endfunction

function NG_Foe takes integer i returns nothing
    set ng_foe[i] = CreateUnit(Player(1), 'hfoo', ng_x - 300.0 - ng_off[i], NG_Lane(i), 0.0)
    call PauseUnit(ng_foe[i], true)
    call SetUnitX(ng_foe[i], ng_x - 300.0 - ng_off[i])
    call SetUnitY(ng_foe[i], NG_Lane(i))
endfunction

function NG_Caster takes integer i, player p, integer id, string spell returns nothing
    set ng_spell[i] = spell
    set ng_cast[i] = null
    if id == 0 then
        return
    endif
    set ng_cast[i] = CreateUnit(p, id, ng_x - 100.0, NG_Lane(i), 180.0)
    call SetUnitAcquireRange(ng_cast[i], 0.0)
    call SetUnitState(ng_cast[i], UNIT_STATE_MANA, 500.0)
    call PauseUnit(ng_cast[i], true)
    call SetUnitInvulnerable(ng_cast[i], true)
endfunction

// Scenes 1 and 2: the watched unit is the netted one.
function NG_Unit takes integer id, integer caster, string spell, real off, string name returns nothing
    local integer i = ng_n + 1
    set ng_n = i
    set ng_name[i] = name
    set ng_off[i] = off
    set ng_unit[i] = CreateUnit(Player(0), id, ng_x - 300.0, NG_Lane(i), 180.0)
    call SetUnitX(ng_unit[i], ng_x - 300.0)
    call SetUnitY(ng_unit[i], NG_Lane(i))
    call SetUnitAcquireRange(ng_unit[i], 0.0)
    call NG_Caster(i, Player(1), caster, spell)
    if ng_scene == 2 then
        call NG_Foe(i)
    endif
    set ng_px[i] = GetUnitX(ng_unit[i])
    set ng_py[i] = GetUnitY(ng_unit[i])
endfunction

// Scene 3: the watched unit is a free Footman that shall fight the netted one.
function NG_Fighter takes integer id, integer caster, string spell, string name returns nothing
    local integer i = ng_n + 1
    set ng_n = i
    set ng_name[i] = name
    set ng_unit[i] = CreateUnit(Player(0), 'hfoo', ng_x - 800.0, NG_Lane(i), 0.0)
    set ng_foe[i] = CreateUnit(Player(1), id, ng_x - 300.0, NG_Lane(i), 180.0)
    call SetUnitX(ng_unit[i], ng_x - 800.0)
    call SetUnitY(ng_unit[i], NG_Lane(i))
    call SetUnitX(ng_foe[i], ng_x - 300.0)
    call SetUnitY(ng_foe[i], NG_Lane(i))
    call SetUnitAcquireRange(ng_unit[i], 0.0)
    call SetUnitAcquireRange(ng_foe[i], 0.0)
    call PauseUnit(ng_unit[i], true)
    call SetUnitInvulnerable(ng_unit[i], true)
    call NG_Caster(i, Player(0), caster, spell)
    set ng_px[i] = GetUnitX(ng_unit[i])
    set ng_py[i] = GetUnitY(ng_unit[i])
endfunction

function NG_Begin takes integer scene returns nothing
    call NG_Clear(Player(0))
    call NG_Clear(Player(1))
    set ng_scene = scene
    set ng_step = 0
    set ng_n = 0
    call NG_Row("scene " + I2S(scene))
    if scene == 1 then
        call NG_Unit('hfoo', 'orai', "ensnare", 147.0, "Footman 147")
        call NG_Unit('hfoo', 'orai', "ensnare", 157.0, "Footman 157")
        call NG_Unit('hfoo', 'orai', "ensnare", 167.0, "Footman 167")
        call NG_Unit('hfoo', 'orai', "ensnare", 177.0, "Footman 177")
        call NG_Unit('hfoo', 'orai', "ensnare", 187.0, "Footman 187")
        call NG_Unit('hfoo', 'orai', "ensnare", 197.0, "Footman 197")
        call NG_Unit('hfoo', 'orai', "ensnare", 207.0, "Footman 207")
        return
    endif
    if scene == 2 then
        call NG_Unit('hrif', 'orai', "ensnare", 400.0, "Rifleman 400")
        call NG_Unit('hgry', 'orai', "ensnare", 420.0, "Gryphon Rider 420")
        call NG_Unit('hgry', 'orai', "ensnare", 250.0, "Gryphon Rider 250")
        call NG_Unit('hgry', 'orai', "ensnare", 150.0, "Gryphon Rider 150")
        call NG_Unit('owyv', 'orai', "ensnare", 400.0, "Wind Rider 400")
        call NG_Unit('hgry', 'ucry', "web", 420.0, "webbed Gryphon Rider 420")
        call NG_Unit('hrif', 'orai', "ensnare", 200.0, "Rifleman 200")
        return
    endif
    call NG_Fighter('hgry', 'orai', "ensnare", "Footman at a netted Gryphon Rider")
    call NG_Fighter('hgry', 'ucry', "web", "Footman at a webbed Gryphon Rider")
    call NG_Fighter('hgyr', 'orai', "ensnare", "Footman at a netted Gyrocopter")
    call NG_Fighter('hrif', 'orai', "ensnare", "Footman at a netted Rifleman")
    call NG_Fighter('hpea', 0, "", "Footman at a free Peasant")
    call NG_Fighter('hkni', 'orai', "ensnare", "Footman at a netted Knight")
    call NG_Fighter('hkni', 0, "", "Footman at a free Knight")
endfunction

function NG_Away takes integer i returns integer
    return R2I(SquareRoot(Pow(GetUnitX(ng_unit[i]) - GetUnitX(ng_foe[i]), 2.0) + Pow(GetUnitY(ng_unit[i]) - GetUnitY(ng_foe[i]), 2.0)) + 0.5)
endfunction

function NG_Lives takes nothing returns nothing
    local integer i = 1
    local string s = "lives"
    local string away = "away"
    loop
        exitwhen i > ng_n
        set s = s + " " + I2S(R2I(GetUnitState(ng_foe[i], UNIT_STATE_LIFE)))
        set away = away + " " + I2S(NG_Away(i))
        set i = i + 1
    endloop
    call NG_Row(s)
    call NG_Row(away)
endfunction

// Quarter seconds.
function NG_Step takes nothing returns nothing
    local integer i = 1
    set ng_step = ng_step + 1
    loop
        exitwhen i > ng_n
        if ng_step == 4 and ng_cast[i] != null then
            call PauseUnit(ng_cast[i], false)
            if not IssueTargetOrder(ng_cast[i], ng_spell[i], ng_unit[i]) and not IssueTargetOrder(ng_cast[i], ng_spell[i], ng_foe[i]) then
                call NG_Row(ng_name[i] + ": " + ng_spell[i] + " refused")
            endif
        elseif ng_step == 14 then
            call RemoveUnit(ng_cast[i])
            if ng_scene == 1 then
                call NG_Foe(i)
            endif
        elseif ng_step == 16 then
            if ng_scene == 3 then
                call PauseUnit(ng_unit[i], false)
            endif
            if not IssueTargetOrder(ng_unit[i], "attack", ng_foe[i]) then
                call NG_Row(ng_name[i] + ": attack refused")
            endif
        endif
        set i = i + 1
    endloop
    if ModuloInteger(ng_step, 4) == 0 and ng_step > 12 then
        call NG_Lives()
    endif
    if ng_step == 48 then
        if ng_scene < 3 then
            call NG_Begin(ng_scene + 1)
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("net-range.txt")
        endif
    endif
endfunction

function NG_First takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NG_Event)
    call NG_Begin(1)
    call TimerStart(CreateTimer(), 0.25, true, function NG_Step)
    call TimerStart(CreateTimer(), 0.1, true, function NG_Poll)
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    set ng_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ng_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ng_clock = CreateTimer()
    call TimerStart(ng_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call NG_Clear(Player(0))
    call NG_Clear(Player(1))
    call NG_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    loop
        exitwhen i > 1
        call SetPlayerTechResearched(Player(i), 'Roen', 1)
        call SetPlayerTechResearched(Player(i), 'Ruwb', 1)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 3.0, false, function NG_First)
endfunction
