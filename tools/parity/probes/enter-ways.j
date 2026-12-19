//===========================================================================
// PROBE (issue #3045): which ways into play raise EVENT_GAME_ENTER_REGION, and when. One region covers the whole map,
// one only the spot of the cases, a start location, so the map centre is not in it. The map's own units go first. Each
// case makes one kind of arrival; its units are removed before the next. Logged in order, with the seconds since the
// case began: a region's filter (f), the enter trigger's action (enter) and the leave trigger's (leave), the summon,
// train, sell, revive, load, construct and death events, and "back" when the native that made the unit returns. "end" names
// the case's two units as it closes. A name ends in * for an illusion, in + for a unit without life, in - for a hidden
// one and is ? for one that is gone.
// Run: tools/oww.py parity tools/parity/probes/enter-ways.j --record --timeout 600
//
// globals
//         integer ent_case = 0
//         integer ent_line = 0
//         boolean ent_quiet = true
//         timer ent_clock = null
//         timer ent_step = null
//         group ent_units = null
//         unit ent_a = null
//         unit ent_b = null
//         region ent_map = null
//         region ent_spot = null
//         real ent_x = 0.0
//         real ent_y = 0.0
// endglobals
//===========================================================================
function Ent_Log takes string s returns nothing
    if not ent_quiet then
        set ent_line = ent_line + 1
        call Preload("PROBE " + I2S(ent_line) + " t=" + R2SW(TimerGetElapsed(ent_clock), 1, 1) + " " + s)
    endif
endfunction

function Ent_Name takes unit u returns string
    local string s = UnitId2String(GetUnitTypeId(u))
    if GetUnitTypeId(u) == 0 then
        return "?"
    endif
    if IsUnitIllusion(u) then
        set s = s + "*"
    endif
    if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 then
        set s = s + "+"
    endif
    if IsUnitHidden(u) then
        set s = s + "-"
    endif
    return s
endfunction

function Ent_FilterMap takes nothing returns boolean
    call Ent_Log("f map " + Ent_Name(GetFilterUnit()))
    return true
endfunction

function Ent_FilterSpot takes nothing returns boolean
    call Ent_Log("f spot " + Ent_Name(GetFilterUnit()))
    return true
endfunction

function Ent_EnterMap takes nothing returns nothing
    call Ent_Log("enter map " + Ent_Name(GetTriggerUnit()))
endfunction

function Ent_EnterSpot takes nothing returns nothing
    call Ent_Log("enter spot " + Ent_Name(GetTriggerUnit()))
endfunction

function Ent_LeaveMap takes nothing returns nothing
    call Ent_Log("leave map " + Ent_Name(GetTriggerUnit()))
endfunction

function Ent_LeaveSpot takes nothing returns nothing
    call Ent_Log("leave spot " + Ent_Name(GetTriggerUnit()))
endfunction

function Ent_Summon takes nothing returns nothing
    call GroupAddUnit(ent_units, GetSummonedUnit())
    call Ent_Log("summon " + Ent_Name(GetSummonedUnit()))
endfunction

function Ent_Trained takes nothing returns nothing
    call GroupAddUnit(ent_units, GetTrainedUnit())
    call Ent_Log("trained " + Ent_Name(GetTrainedUnit()))
endfunction

function Ent_Sold takes nothing returns nothing
    call GroupAddUnit(ent_units, GetSoldUnit())
    call Ent_Log("sold " + Ent_Name(GetSoldUnit()))
endfunction

function Ent_Revived takes nothing returns nothing
    call Ent_Log("revived " + Ent_Name(GetTriggerUnit()))
endfunction

function Ent_Loaded takes nothing returns nothing
    call Ent_Log("loaded " + Ent_Name(GetLoadedUnit()))
endfunction

function Ent_Started takes nothing returns nothing
    call GroupAddUnit(ent_units, GetConstructingStructure())
    call Ent_Log("construct " + Ent_Name(GetConstructingStructure()))
endfunction

function Ent_Death takes nothing returns nothing
    call Ent_Log("death " + Ent_Name(GetTriggerUnit()))
endfunction

function Ent_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    if e == EVENT_PLAYER_UNIT_SELL then
        call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), e, null)
    endif
    call TriggerAddAction(t, c)
endfunction

// A unit of the scene. It stands before the case's log begins.
function Ent_Make takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, ent_x + x, ent_y + y, 270.0)
    call GroupAddUnit(ent_units, u)
    return u
endfunction

function Ent_Hero takes integer id, integer abil returns unit
    local unit u = Ent_Make(Player(0), id, 0.0, 0.0)
    call SetHeroLevel(u, 6, false)
    if abil != 0 then
        call SelectHeroSkill(u, abil)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    return u
endfunction

function Ent_Corpse takes player p returns nothing
    call KillUnit(Ent_Make(p, 'hfoo', 60.0, -150.0))
endfunction

function Ent_Kill takes nothing returns nothing
    call UnitDamageTarget(ent_b, ent_a, 100000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call Ent_Log("back")
endfunction

// The scenes, one second before each case.
function Ent_Scene takes integer i returns nothing
    set ent_a = null
    set ent_b = null
    if i == 1 then
        set ent_a = Ent_Hero('Hamg', 'AHwe')
    elseif i == 2 then
        set ent_a = Ent_Hero('Obla', 'AOmi')
    elseif i == 3 or i == 4 then
        call Ent_Corpse(Player(PLAYER_NEUTRAL_PASSIVE))
        if i == 3 then
            set ent_a = Ent_Make(Player(0), 'unec', 0.0, 0.0)
            call IssueImmediateOrder(ent_a, "raisedeadoff")
            call SetUnitState(ent_a, UNIT_STATE_MANA, 200.0)
        else
            set ent_a = Ent_Hero('Udea', 'AUan')
        endif
    elseif i == 5 then
        call Ent_Corpse(Player(0))
        set ent_a = Ent_Hero('Hpal', 'AHre')
    elseif i == 6 or i == 7 then
        set ent_a = Ent_Hero('Hpal', 0)
        set ent_b = Ent_Make(Player(0), 'hfoo', 150.0, 0.0)
    elseif i == 8 then
        set ent_a = Ent_Hero('Otch', 'AOre')
        set ent_b = Ent_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', 300.0, 0.0)
    elseif i == 9 or i == 18 then
        set ent_a = Ent_Make(Player(0), 'Hamg', 0.0, 0.0)
        if i == 18 then
            set ent_b = Ent_Make(Player(0), 'halt', -384.0, 0.0)
        endif
        call KillUnit(ent_a)
    elseif i == 10 then
        set ent_a = Ent_Make(Player(0), 'htow', 0.0, 0.0)
    elseif i == 11 then
        set ent_a = Ent_Make(Player(0), 'nzep', 0.0, 0.0)
        set ent_b = Ent_Make(Player(0), 'hfoo', 100.0, 0.0)
    elseif i == 12 then
        set ent_a = Ent_Make(Player(0), 'hfoo', 0.0, 0.0)
    elseif i == 13 then
        set ent_a = Ent_Make(Player(0), 'hpea', 0.0, 0.0)
    elseif i == 14 then
        set ent_a = Ent_Make(Player(0), 'Hamg', 0.0, 0.0)
    elseif i == 16 then
        set ent_a = Ent_Make(Player(0), 'usap', -256.0, 0.0)
        set ent_b = Ent_Make(Player(0), 'uaco', 100.0, 0.0)
    elseif i == 17 then
        set ent_b = Ent_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', 448.0, 0.0)
        call SetResourceAmount(ent_b, 5000)
        set ent_a = Ent_Make(Player(0), 'hpea', 100.0, 0.0)
    elseif i == 19 then
        set ent_a = Ent_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', 0.0, 128.0)
        call AddUnitToStock(ent_a, 'nthr', 1, 1)
        set ent_b = Ent_Make(Player(0), 'hfoo', 0.0, -200.0)
    elseif i == 20 then
        set ent_a = Ent_Make(Player(0), 'earc', 0.0, 0.0)
        set ent_b = Ent_Make(Player(0), 'ehip', 150.0, 0.0)
    elseif i == 21 then
        set ent_a = Ent_Make(Player(0), 'ehpr', 0.0, 0.0)
    elseif i == 23 then
        set ent_a = Ent_Hero('Hpal', 0)
    elseif i == 24 then
        set ent_a = Ent_Make(Player(0), 'hphx', 0.0, 0.0)
    elseif i == 27 then
        set ent_a = Ent_Hero('Nplh', 'ANdo')
        set ent_b = Ent_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 300.0, 0.0)
        call PauseUnit(ent_b, true)
    endif
endfunction

function Ent_Store takes nothing returns nothing
    local gamecache c = InitGameCache("enterways.w3v")
    call StoreUnit(c, "a", "b", ent_a)
    call RemoveUnit(ent_a)
    call GroupAddUnit(ent_units, RestoreUnit(c, "a", "b", Player(0), ent_x + 50.0, ent_y, 270.0))
endfunction

// What each case does, and how long it is watched.
function Ent_Act takes integer i returns real
    local item it
    local boolean ok = true
    local real seconds = 4.0
    if i == 0 then
        call Ent_Make(Player(0), 'hfoo', 0.0, 0.0)
    elseif i == 1 then
        set ok = IssueImmediateOrder(ent_a, "waterelemental")
    elseif i == 2 then
        set ok = IssueImmediateOrder(ent_a, "mirrorimage")
    elseif i == 3 then
        set ok = IssueImmediateOrder(ent_a, "raisedead")
    elseif i == 4 then
        set ok = IssueImmediateOrder(ent_a, "animatedead")
    elseif i == 5 then
        set ok = IssueImmediateOrder(ent_a, "resurrection")
    elseif i == 6 then
        set it = UnitAddItemById(ent_a, 'will')
        set ok = UnitUseItemTarget(ent_a, it, ent_b)
    elseif i == 7 then
        set it = UnitAddItemById(ent_a, 'fgsk')
        set ok = UnitUseItem(ent_a, it)
    elseif i == 8 then
        call Ent_Kill()
        set seconds = 9.0
    elseif i == 9 then
        set ok = ReviveHero(ent_a, ent_x, ent_y, false)
    elseif i == 10 then
        set ok = IssueImmediateOrderById(ent_a, 'hpea')
        set seconds = 18.0
    elseif i == 11 then
        set ok = IssueTargetOrder(ent_a, "load", ent_b)
        set seconds = 8.0
    elseif i == 12 then
        call ShowUnit(ent_a, false)
        set seconds = 6.0
    elseif i == 13 then
        set ok = IssueBuildOrderById(ent_a, 'hhou', ent_x + 256.0, ent_y - 256.0)
    elseif i == 14 then
        call Ent_Store()
    elseif i == 15 then
        call GroupAddUnit(ent_units, CreateCorpse(Player(0), 'hfoo', ent_x, ent_y, 270.0))
    elseif i == 16 then
        set ok = IssueTargetOrder(ent_a, "sacrifice", ent_b)
        set seconds = 20.0
    elseif i == 17 then
        set ok = IssueTargetOrder(ent_a, "harvest", ent_b)
        set seconds = 8.0
    elseif i == 18 then
        set ok = IssueTargetOrder(ent_b, "revive", ent_a)
        set seconds = 60.0
    elseif i == 19 then
        set ok = IssueNeutralImmediateOrderById(Player(0), ent_a, 'nthr')
    elseif i == 20 then
        set ok = IssueTargetOrder(ent_a, "coupletarget", ent_b)
        set seconds = 6.0
    elseif i == 21 then
        set ok = IssueImmediateOrder(ent_a, "decouple")
    elseif i == 22 then
        set ent_a = Ent_Make(Player(0), 'umtw', 0.0, 0.0)
        set seconds = 18.0
    elseif i == 23 then
        set it = CreateItem('rreb', ent_x + 600.0, ent_y)
        call SetItemDropID(it, 'hfoo')
        set ok = UnitAddItem(ent_a, it)
    elseif i == 24 then
        call KillUnit(ent_a)
        set seconds = 18.0
    elseif i == 25 then
        set ent_a = Ent_Make(Player(0), 'ugrv', 0.0, 0.0)
        set seconds = 18.0
    elseif i == 26 then
        set ent_a = CreateBlightedGoldmine(Player(0), ent_x, ent_y, 270.0)
    elseif i == 27 then
        set ok = IssueTargetOrder(ent_a, "doom", ent_b)
        set seconds = 8.0
    endif
    if ok then
        call Ent_Log("back")
    else
        call Ent_Log("back refused")
    endif
    return seconds
endfunction

function Ent_Title takes integer i returns string
    if i < 5 then
        return SubString("create  spell   mirror  raise   animate ", i * 8, i * 8 + 8)
    elseif i < 10 then
        return SubString("raisedupwand    figurinereborn  revive  ", (i - 5) * 8, (i - 5) * 8 + 8)
    elseif i < 15 then
        return SubString("train   unload  hide    build   restore ", (i - 10) * 8, (i - 10) * 8 + 8)
    endif
    if i < 20 then
        return SubString("corpse  sacrificmine    altar   hire    ", (i - 15) * 8, (i - 15) * 8 + 8)
    elseif i < 25 then
        return SubString("couple  decoupleexhume  rune    egg     ", (i - 20) * 8, (i - 20) * 8 + 8)
    endif
    return SubString("grave   blight  doom    ", (i - 25) * 8, (i - 25) * 8 + 8)
endfunction

function Ent_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Ent_Near takes nothing returns boolean
    return GetOwningPlayer(GetFilterUnit()) == Player(0) or GetUnitTypeId(GetFilterUnit()) == 'ngol'
endfunction

// The second half of the cases with two steps.
function Ent_Half takes nothing returns nothing
    if ent_case == 11 then
        call Ent_Log("half " + Ent_Name(ent_a) + " " + Ent_Name(ent_b))
        call IssuePointOrder(ent_a, "unloadall", GetUnitX(ent_a), GetUnitY(ent_a))
        call Ent_Log("back")
    elseif ent_case == 12 then
        call Ent_Log("half " + Ent_Name(ent_a))
        call ShowUnit(ent_a, true)
        call Ent_Log("back")
    elseif ent_case == 27 then
        call Ent_Log("half " + Ent_Name(ent_b))
        call KillUnit(ent_b)
        call Ent_Log("back")
    endif
endfunction

function Ent_Begin takes nothing returns nothing
    set ent_quiet = false
    call TimerStart(ent_clock, 1000.0, false, null)
    call Preload("PROBE case " + I2S(ent_case) + " " + Ent_Title(ent_case))
    call TimerStart(CreateTimer(), 4.0, false, function Ent_Half)
    call TimerStart(ent_step, Ent_Act(ent_case), false, null)
endfunction

function Ent_Next takes nothing returns nothing
    call Ent_Log("end " + Ent_Name(ent_a) + " " + Ent_Name(ent_b))
    set ent_quiet = true
    call ForGroup(ent_units, function Ent_RemoveOne)
    call GroupClear(ent_units)
    call GroupEnumUnitsInRange(ent_units, ent_x, ent_y, 1000.0, Filter(function Ent_Near))
    call ForGroup(ent_units, function Ent_RemoveOne)
    call GroupClear(ent_units)
    set ent_case = ent_case + 1
    if ent_case > 27 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("enterways3045.txt")
        return
    endif
    call Ent_Scene(ent_case)
    // The fallen Hero's body goes first, and Raise Dead takes no corpse that still falls.
    if ent_case == 3 or ent_case == 9 or ent_case == 18 then
        call TimerStart(CreateTimer(), 6.0, false, function Ent_Begin)
    else
        call TimerStart(CreateTimer(), 1.0, false, function Ent_Begin)
    endif
endfunction

function Ent_RemoveAll takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Ent_RemoveOne)
    call DestroyGroup(g)
endfunction

function Ent_Region takes region r, code filter, code enter, code leave returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterEnterRegion(t, r, Filter(filter))
    call TriggerAddAction(t, enter)
    set t = CreateTrigger()
    call TriggerRegisterLeaveRegion(t, r, null)
    call TriggerAddAction(t, leave)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set ent_clock = CreateTimer()
    set ent_step = CreateTimer()
    set ent_units = CreateGroup()
    set ent_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set ent_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call Ent_RemoveAll()
    set ent_map = CreateRegion()
    set ent_spot = CreateRegion()
    // 1.29.2 takes the region whose rectangle came last first (enter-region-order.j), so the map's comes last.
    call RegionAddRect(ent_spot, Rect(ent_x - 896.0, ent_y - 896.0, ent_x + 896.0, ent_y + 896.0))
    call RegionAddRect(ent_map, GetWorldBounds())
    call Ent_Region(ent_map, function Ent_FilterMap, function Ent_EnterMap, function Ent_LeaveMap)
    call Ent_Region(ent_spot, function Ent_FilterSpot, function Ent_EnterSpot, function Ent_LeaveSpot)
    call Ent_On(EVENT_PLAYER_UNIT_SUMMON, function Ent_Summon)
    call Ent_On(EVENT_PLAYER_UNIT_TRAIN_FINISH, function Ent_Trained)
    call Ent_On(EVENT_PLAYER_UNIT_SELL, function Ent_Sold)
    call Ent_On(EVENT_PLAYER_HERO_REVIVE_FINISH, function Ent_Revived)
    call Ent_On(EVENT_PLAYER_UNIT_LOADED, function Ent_Loaded)
    call Ent_On(EVENT_PLAYER_UNIT_CONSTRUCT_START, function Ent_Started)
    call Ent_On(EVENT_PLAYER_UNIT_DEATH, function Ent_Death)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
    call SetPlayerTechResearched(Player(0), 'Reht', 1)
    call SetPlayerTechResearched(Player(0), 'Ruex', 1)
    call TriggerRegisterTimerExpireEvent(t, ent_step)
    call TriggerAddAction(t, function Ent_Next)
    set ent_case = -1
    call TimerStart(ent_step, 1.0, false, null)
endfunction
