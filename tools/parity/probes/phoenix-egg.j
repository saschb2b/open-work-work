//===========================================================================
// PROBE: what a Phoenix's end is to a script. KillUnit, a Hero's blow, the end of a timed life, RemoveUnit and an
// exploding one, then the egg's own end and its hatching. A row lists the events heard (89 its widget's death, 20 and 53
// its two death events, 59 the life limit, 38-40 its orders, 25 and 26 a summon) and the state after: P a Phoenix, E an
// egg, ? another type, its life, user data, whether it is still in a group and hidden, the killer's experience, and how
// many units its player has.
//
// globals
//     string seen = ""
//     unit u = null
//     unit hero = null
//     unit rifle = null
//     group g = null
//     integer step = 0
//     integer count = 0
//     trigger listener = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function T takes unit whichUnit returns string
    if GetUnitTypeId(whichUnit) == 'hphx' then
        return "P"
    elseif GetUnitTypeId(whichUnit) == 'hpxe' then
        return "E"
    elseif GetUnitTypeId(whichUnit) == 0 then
        return "0"
    elseif GetUnitTypeId(whichUnit) == 'hfoo' then
        return "F"
    endif
    return "?"
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    set seen = seen + " " + I2S(id) + T(GetTriggerUnit())
    if GetTriggerUnit() != u then
        set seen = seen + "x"
    endif
    if id >= 38 and id <= 40 then
        set seen = seen + "=" + I2S(GetIssuedOrderId())
    endif
endfunction

function CountOne takes nothing returns nothing
    set count = count + 1
endfunction

function Row takes string s returns nothing
    local group all = CreateGroup()
    set count = 0
    call GroupEnumUnitsOfPlayer(all, Player(15), null)
    call ForGroup(all, function CountOne)
    call DestroyGroup(all)
    set s = s + ":" + seen + " | " + T(u) + " life " + I2S(R2I(GetWidgetLife(u) + 0.5)) + " data " + I2S(GetUnitUserData(u))
    if IsUnitInGroup(u, g) then
        set s = s + " grouped"
    endif
    if IsUnitHidden(u) then
        set s = s + " hidden"
    endif
    if IsUnitType(u, UNIT_TYPE_DEAD) then
        set s = s + " dead"
    endif
    if hero != null then
        set s = s + " xp " + I2S(GetHeroXP(hero))
    endif
    call P(s + " units " + I2S(count) + " food " + I2S(GetPlayerState(Player(15), PLAYER_STATE_RESOURCE_FOOD_USED)))
    set seen = ""
endfunction

function New takes integer id returns nothing
    set u = CreateUnit(Player(15), id, 300.0, 300.0, 90.0)
    call SetUnitUserData(u, 7)
    call GroupAddUnit(g, u)
    call TriggerRegisterDeathEvent(listener, u)
    call TriggerRegisterUnitEvent(listener, u, EVENT_UNIT_DEATH)
    call TriggerRegisterUnitStateEvent(listener, u, UNIT_STATE_LIFE, LESS_THAN, 1.0)
    set seen = ""
endfunction

function Step takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call New('hphx')
        call Row("a Phoenix")
        call KillUnit(u)
        call Row("KillUnit")
    elseif step == 2 then
        call Row("1 s later")
    elseif step == 10 then
        call Row("9 s later")
    elseif step == 13 then
        call Row("12 s later")
        call KillUnit(u)
        call Row("KillUnit again")
    elseif step == 14 then
        call Row("1 s later")
        call KillUnit(u)
        call Row("KillUnit of the egg")
    elseif step == 15 then
        call Row("1 s later")
        call RemoveUnit(u)
    elseif step == 16 then
        call Row("removed")
        set hero = CreateUnit(Player(0), 'Hpal', 0.0, 300.0, 0.0)
        call New('hphx')
        call SetUnitFacing(u, 90.0)
        call UnitDamageTarget(hero, u, 100000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)
        call Row("a Paladin's blow")
    elseif step == 17 then
        call Row("1 s later")
        call UnitDamageTarget(hero, u, 100000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)
        call Row("a Paladin's blow to the egg")
    elseif step == 18 then
        call Row("1 s later")
        call RemoveUnit(u)
    elseif step == 19 then
        call Row("removed")
        call New('hphx')
        call UnitApplyTimedLife(u, 'BTLF', 0.5)
    elseif step == 20 then
        call Row("its time is up")
        call RemoveUnit(u)
        call Row("RemoveUnit of the egg")
    elseif step == 21 then
        call Row("1 s later")
        call New('hphx')
        call RemoveUnit(u)
        call Row("RemoveUnit of a Phoenix")
    elseif step == 22 then
        call Row("1 s later")
        call New('hphx')
        call SetUnitExploded(u, true)
        call KillUnit(u)
        call Row("an exploding one")
    elseif step == 23 then
        call Row("1 s later")
        call New('hfoo')
        call UnitAddAbility(u, 'Aphx')
        call KillUnit(u)
        call Row("a Footman with Aphx")
    elseif step == 24 then
        call Row("1 s later")
    elseif step == 35 then
        call Row("12 s later")
        call RemoveUnit(u)
    elseif step == 36 then
        call Row("removed")
        set rifle = CreateUnit(Player(0), 'hrif', 0.0, 200.0, 0.0)
        call New('hphx')
        call SetUnitInvulnerable(rifle, true)
        call IssueTargetOrder(rifle, "attack", u)
    elseif step == 38 then
        set seen = ""
        call Row("shot at by a Rifleman, whose order is " + I2S(GetUnitCurrentOrder(rifle)))
        call KillUnit(u)
        call Row("KillUnit, the Rifleman's order is " + I2S(GetUnitCurrentOrder(rifle)))
    elseif step == 41 then
        call Row("3 s later, the Rifleman's order is " + I2S(GetUnitCurrentOrder(rifle)))
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("phoenix-egg.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set g = CreateGroup()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TimerStart(CreateTimer(), 1.0, true, function Step)
endfunction
