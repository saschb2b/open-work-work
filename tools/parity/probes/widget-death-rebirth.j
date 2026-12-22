//===========================================================================
// PROBE: whether a widget's death (TriggerRegisterDeathEvent, 89) comes for a unit that rises again: a Tauren
// Chieftain with Reincarnation, a Paladin with an Ankh, a Phoenix, and for an illusion, a mechanical unit, a unit
// with a timed life, a building under construction that is cancelled and one that is unsummoned. 59 is the life limit,
// 20 and 53 the unit's two death events.
//
// globals
//     string seen = ""
//     unit u = null
//     unit mirror = null
//     integer step = 0
//     trigger listener = null
//     group found = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    set seen = seen + " " + I2S(id)
    if GetTriggerUnit() == mirror then
        set seen = seen + "i"
    elseif GetTriggerUnit() != u then
        set seen = seen + "?" + I2S(GetUnitTypeId(GetTriggerUnit()))
    endif
    set seen = seen + ":" + I2S(R2I(GetWidgetLife(GetTriggerWidget()) + 0.5))
endfunction

function Row takes string s returns nothing
    call P(s + ":" + seen + " life " + I2S(R2I(GetWidgetLife(u) + 0.5)))
    set seen = ""
endfunction

function Hear takes unit whichUnit returns nothing
    call TriggerRegisterDeathEvent(listener, whichUnit)
    call TriggerRegisterUnitEvent(listener, whichUnit, EVENT_UNIT_DEATH)
    call TriggerRegisterUnitStateEvent(listener, whichUnit, UNIT_STATE_LIFE, LESS_THAN, 1.0)
endfunction

function New takes integer id returns nothing
    set u = CreateUnit(Player(15), id, 300.0, 300.0, 0.0)
    call Hear(u)
    set seen = ""
endfunction

function FindImage takes nothing returns nothing
    if IsUnitIllusion(GetEnumUnit()) then
        set mirror = GetEnumUnit()
    endif
endfunction

function Step takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call New('Otch')
        call SetHeroLevel(u, 10, false)
        call SelectHeroSkill(u, 'AOre')
        call KillUnit(u)
        call Row("KillUnit with Reincarnation")
    elseif step == 5 then
        call Row("5 s later")
        call KillUnit(u)
        call Row("KillUnit again")
        call RemoveUnit(u)
    elseif step == 6 then
        call Row("removed")
        call New('Hpal')
        call UnitAddItem(u, CreateItem('ankh', 0.0, 0.0))
        call KillUnit(u)
        call Row("KillUnit with an Ankh")
    elseif step == 12 then
        call Row("6 s later")
        call UnitAddItem(u, CreateItem('ankh', 0.0, 0.0))
        call KillUnit(u)
        call Row("KillUnit with another Ankh")
        call RemoveUnit(u)
    elseif step == 13 then
        call Row("removed on its way back")
        set mirror = null
        call New('hphx')
        call KillUnit(u)
        call Row("KillUnit of a Phoenix")
    elseif step == 15 then
        call Row("2 s later")
        call New('Obla')
        call SetHeroLevel(u, 6, false)
        call SelectHeroSkill(u, 'AOmi')
        call SelectHeroSkill(u, 'AOmi')
        call SelectHeroSkill(u, 'AOmi')
        call IssueImmediateOrder(u, "mirrorimage")
    elseif step == 18 then
        call GroupEnumUnitsOfPlayer(found, Player(15), null)
        call ForGroup(found, function FindImage)
        call P("an image " + I2S(GetUnitTypeId(mirror)))
        call Hear(mirror)
        set seen = ""
        call KillUnit(mirror)
        call Row("KillUnit of an image")
    elseif step == 20 then
        call Row("2 s later")
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("widget-death-rebirth.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set found = CreateGroup()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call TriggerRegisterPlayerUnitEvent(listener, Player(15), EVENT_PLAYER_UNIT_DEATH, null)
    call TimerStart(CreateTimer(), 1.0, true, function Step)
endfunction
