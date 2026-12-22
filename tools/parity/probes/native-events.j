//===========================================================================
// PROBE: which triggers a native runs before it returns. One call each second, given to units of player 15. A row has
// the events that ran inside the call, and the next one those that came after it, until the next call. An event is its
// id, with what the script reads in it: a Hero's level, the owner, the life, whether the unit still carries the item.
//
// globals
//     string seen = ""
//     string label = ""
//     integer step = 0
//     unit hero = null
//     unit foot = null
//     unit hitter = null
//     unit hall = null
//     item thing = null
//     trigger listener = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function OnEvent takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerEventId())
    local unit u = GetTriggerUnit()
    local string s = " " + I2S(id)
    if id == 41 or id == 78 then
        set s = s + ":" + I2S(GetHeroLevel(u)) + B(GetLevelingUnit() == u)
    elseif id == 42 or id == 79 then
        set s = s + ":" + I2S(GetLearnedSkillLevel()) + "/" + I2S(GetHeroSkillPoints(u))
    elseif id == 273 or id == 290 then
        set s = s + ":" + I2S(GetPlayerId(GetOwningPlayer(u))) + "<" + I2S(GetPlayerId(GetChangingUnitPrevOwner()))
    elseif id == 48 or id == 49 or id == 50 or id == 85 or id == 86 or id == 87 then
        set s = s + ":" + B(UnitHasItem(u, GetManipulatedItem())) + B(GetManipulatedItem() == thing)
    elseif id == 20 or id == 53 or id == 59 or id == 52 then
        set s = s + ":" + I2S(R2I(GetWidgetLife(u)))
    endif
    set seen = seen + s
endfunction

function Listen takes unit u returns nothing
    local integer i = 52
    loop
        exitwhen i > 88
        if i != 59 and i != 60 and i != 61 and (i < 75 or i > 77) then
            call TriggerRegisterUnitEvent(listener, u, ConvertUnitEvent(i))
        endif
        set i = i + 1
    endloop
    call TriggerRegisterUnitEvent(listener, u, ConvertUnitEvent(290))
endfunction

function ListenPlayer takes player p returns nothing
    local integer i = 18
    loop
        exitwhen i > 51
        if i < 38 or i > 40 then
            call TriggerRegisterPlayerUnitEvent(listener, p, ConvertPlayerUnitEvent(i), null)
        endif
        set i = i + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(listener, p, ConvertPlayerUnitEvent(273), null)
endfunction

function NewFoot takes nothing returns nothing
    set foot = CreateUnit(Player(15), 'hfoo', 300.0, 300.0, 0.0)
    call Listen(foot)
    call TriggerRegisterUnitStateEvent(listener, foot, UNIT_STATE_LIFE, LESS_THAN, 100.0)
endfunction

function Case1 takes nothing returns nothing
    set label = "SetHeroLevel 3"
    call SetHeroLevel(hero, 3, false)
endfunction
function Case2 takes nothing returns nothing
    set label = "SetHeroLevel 3 again"
    call SetHeroLevel(hero, 3, false)
endfunction
function Case3 takes nothing returns nothing
    set label = "AddHeroXP 1500"
    call AddHeroXP(hero, 1500, false)
endfunction
function Case4 takes nothing returns nothing
    set label = "SetHeroXP 4000"
    call SetHeroXP(hero, 4000, false)
endfunction
function Case5 takes nothing returns nothing
    set label = "UnitStripHeroLevel"
    call UnitStripHeroLevel(hero, 1)
endfunction
function Case6 takes nothing returns nothing
    set label = "SelectHeroSkill"
    call SelectHeroSkill(hero, 'AHhb')
endfunction
function Case7 takes nothing returns nothing
    set label = "SelectHeroSkill twice"
    call SelectHeroSkill(hero, 'AHhb')
    call SelectHeroSkill(hero, 'AHad')
endfunction
function Case8 takes nothing returns nothing
    set label = "SetUnitOwner"
    call SetUnitOwner(foot, Player(0), true)
endfunction
function Case9 takes nothing returns nothing
    set label = "SetUnitOwner back"
    call SetUnitOwner(foot, Player(15), true)
endfunction
function Case10 takes nothing returns nothing
    set label = "SetUnitOwner to its owner"
    call SetUnitOwner(foot, Player(15), true)
endfunction
function Case11 takes nothing returns nothing
    set label = "SetWidgetLife 50"
    call SetWidgetLife(foot, 50.0)
endfunction
function Case12 takes nothing returns nothing
    set label = "SetWidgetLife 40"
    call SetWidgetLife(foot, 40.0)
endfunction
function Case13 takes nothing returns nothing
    set label = "SetUnitState 300 then 60"
    call SetUnitState(foot, UNIT_STATE_LIFE, 300.0)
    call SetUnitState(foot, UNIT_STATE_LIFE, 60.0)
endfunction
function Case14 takes nothing returns nothing
    set label = "UnitDamageTarget to 90"
    call SetUnitState(foot, UNIT_STATE_LIFE, 300.0)
    call UnitDamageTarget(hitter, foot, 210.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
endfunction
function Case15 takes nothing returns nothing
    set label = "UnitAddItemById"
    set thing = UnitAddItemById(hero, 'ratf')
endfunction
function Case16 takes nothing returns nothing
    set label = "UnitRemoveItem"
    call UnitRemoveItem(hero, thing)
endfunction
function Case17 takes nothing returns nothing
    set label = "UnitAddItem"
    call UnitAddItem(hero, thing)
endfunction
function Case18 takes nothing returns nothing
    set label = "UnitDropItemPoint"
    call UnitDropItemPoint(hero, thing, GetUnitX(hero) + 40.0, GetUnitY(hero))
endfunction
function Case19 takes nothing returns nothing
    set label = "SetItemPosition of a carried one"
    call UnitAddItem(hero, thing)
    set seen = seen + " /"
    call SetItemPosition(thing, 0.0, 0.0)
endfunction
function Case20 takes nothing returns nothing
    set label = "RemoveItem of a carried one"
    call UnitAddItem(hero, thing)
    set seen = seen + " /"
    call RemoveItem(thing)
endfunction
function Case21 takes nothing returns nothing
    set label = "UnitDamagePoint"
    call UnitDamagePoint(hitter, 0.0, 60.0, GetUnitX(foot), GetUnitY(foot), 9999.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
endfunction
function Case22 takes nothing returns nothing
    set label = "SetUnitExploded and KillUnit"
    call NewFoot()
    call SetUnitExploded(foot, true)
    call KillUnit(foot)
endfunction
function Case23 takes nothing returns nothing
    set label = "UnitApplyTimedLife"
    call NewFoot()
    call UnitApplyTimedLife(foot, 'BTLF', 0.01)
endfunction
function Case24 takes nothing returns nothing
    set label = "RemoveUnit"
    call NewFoot()
    call RemoveUnit(foot)
endfunction
function Case25 takes nothing returns nothing
    set label = "train"
    call IssueImmediateOrderById(hall, 'hpea')
endfunction
function Case26 takes nothing returns nothing
    set label = "cancel the training"
    call IssueImmediateOrderById(hall, 851976)
endfunction
function Case27 takes nothing returns nothing
    set label = "upgrade"
    call IssueImmediateOrderById(hall, 'hkee')
endfunction
function Case28 takes nothing returns nothing
    set label = "UnitSetUpgradeProgress 50"
    call UnitSetUpgradeProgress(hall, 50)
endfunction
function Case29 takes nothing returns nothing
    set label = "cancel the upgrade"
    call IssueImmediateOrderById(hall, 851976)
endfunction
function Case30 takes nothing returns nothing
    set label = "upgrade and finish it"
    call IssueImmediateOrderById(hall, 'hkee')
    set seen = seen + " /"
    call UnitSetUpgradeProgress(hall, 100)
endfunction
function Case31 takes nothing returns nothing
    set label = "KillUnit of a Hero"
    call KillUnit(hero)
endfunction
function Case32 takes nothing returns nothing
    set label = "4 s after"
endfunction
function Case36 takes nothing returns nothing
    set label = "ReviveHero"
    call ReviveHero(hero, 0.0, 600.0, false)
endfunction
function Case37 takes nothing returns nothing
    set label = "SetPlayerTechResearched"
    call SetPlayerTechResearched(Player(15), 'Rhme', 1)
endfunction
function Case38 takes nothing returns nothing
    set label = "KillUnit of the hall"
    call KillUnit(hall)
endfunction

function Step takes nothing returns nothing
    if label != "" then
        call P(label + " later" + seen)
    endif
    set step = step + 1
    set seen = ""
    set label = ""
    if step > 39 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("native-events.txt")
        return
    endif
    call ExecuteFunc("Case" + I2S(step))
    if label != "" then
        call P(label + " in it" + seen)
        set seen = ""
    endif
endfunction

function Case33 takes nothing returns nothing
endfunction
function Case34 takes nothing returns nothing
endfunction
function Case35 takes nothing returns nothing
endfunction
function Case39 takes nothing returns nothing
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set listener = CreateTrigger()
    call TriggerAddAction(listener, function OnEvent)
    call ListenPlayer(Player(15))
    call ListenPlayer(Player(0))
    call SetPlayerState(Player(15), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(15), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    set hero = CreateUnit(Player(15), 'Hpal', 0.0, 300.0, 0.0)
    set hitter = CreateUnit(Player(15), 'hpea', 0.0, -300.0, 0.0)
    set hall = CreateUnit(Player(15), 'htow', -1200.0, 0.0, 0.0)
    call NewFoot()
    call Listen(hero)
    call Listen(hall)
    call TimerStart(CreateTimer(), 1.00, true, function Step)
endfunction
