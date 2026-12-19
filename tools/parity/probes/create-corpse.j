// PROBE (issue #3074): what CreateCorpse makes in 1.29.2, how long it lasts, and what UnitSuspendDecay does. The map's
// own units go first. Play it with the decay constants of create-corpse-misc.txt (flesh 4, bones 10, buildings 7, Heroes
// 6 s), so that every phase has a length of its own.
//   made   each type at once after the native: type, owner, life, offset from the asked place, facing, dead, hidden,
//          food used, current order
//   on     corpses laid on a living unit, on another corpse, on a Farm and off the map, and a living unit off the map
//   hidden   whether the dead Paladin s6 reads as hidden, while it dissipates and when it waits for an Altar
//   death, decay, revivable   the events of Player 0's and the hostile player's units, with the time since the start
//   gone   when the handle was removed (polled every 0.1 s)
// The "s" rows are units whose decay a script suspends: s1 a corpse at once, resumed at 20 s; s2 a corpse at 8 s (bones),
// resumed at 20; s3 a Footman as it is killed, resumed at 20; s4 a living Footman, killed at 2, resumed at 25; s5 a corpse
// suspended twice and resumed once at 20; s6 a killed Paladin, resumed at 20; s7 a killed Farm, resumed at 20; s8 and s9
// Blizzard.j's permanent corpses of flesh and of bones; s10 a corpse at 2 s (flesh), resumed at 20.
// Run: tools/oww.py parity create-corpse --ensure --timeout 120 --import war3mapMisc.txt=tools/parity/probes/create-corpse-misc.txt
// globals
//     unit array cco_unit
//     string array cco_name
//     integer cco_n = 0
//     timer cco_clock = null
//     unit array cco_s
//     real cco_x = 0.0
//     real cco_y = 0.0
// endglobals

function CCO_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(cco_clock), 1, 1) + " " + s)
endfunction

function CCO_Name takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= cco_n
        if cco_unit[i] == u then
            return cco_name[i]
        endif
        set i = i + 1
    endloop
    return "? " + UnitId2String(GetUnitTypeId(u))
endfunction

function CCO_Add takes unit u, string name returns unit
    set cco_unit[cco_n] = u
    set cco_name[cco_n] = name
    set cco_n = cco_n + 1
    return u
endfunction

function CCO_Bool takes boolean b, string yes returns string
    if b then
        return " " + yes
    endif
    return ""
endfunction

function CCO_Show takes unit u, string name, real x, real y returns nothing
    if u == null then
        call CCO_Log("made " + name + " null")
        return
    endif
    call CCO_Log("made " + name + " " + UnitId2String(GetUnitTypeId(u)) + " p" + I2S(GetPlayerId(GetOwningPlayer(u))) + " life=" + R2SW(GetUnitState(u, UNIT_STATE_LIFE), 1, 1) + "/" + R2SW(GetUnitState(u, UNIT_STATE_MAX_LIFE), 1, 1) + " off=" + R2SW(GetUnitX(u) - x, 1, 1) + "," + R2SW(GetUnitY(u) - y, 1, 1) + " face=" + R2SW(GetUnitFacing(u), 1, 1) + CCO_Bool(IsUnitType(u, UNIT_TYPE_DEAD), "dead") + CCO_Bool(IsUnitHidden(u), "hidden") + " food=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)) + " order=" + I2S(GetUnitCurrentOrder(u)))
endfunction

function CCO_Make takes integer owner, integer id, string name, real facing returns nothing
    local real x = cco_x + 200.0 * ModuloInteger(cco_n, 8)
    local real y = cco_y - 200.0 * (cco_n / 8)
    call CCO_Show(CCO_Add(CreateCorpse(Player(owner), id, x, y, facing), name), name, x, y)
endfunction

function CCO_On takes string name, real x, real y returns nothing
    call CCO_Show(CCO_Add(CreateCorpse(Player(0), 'hfoo', x, y, 90.0), name), name, x, y)
endfunction

function CCO_Death takes nothing returns nothing
    call CCO_Log("death " + CCO_Name(GetTriggerUnit()))
endfunction

function CCO_Decay takes nothing returns nothing
    call CCO_Log("decay " + CCO_Name(GetTriggerUnit()) + CCO_Bool(GetDecayingUnit() == GetTriggerUnit(), "same"))
endfunction

function CCO_Revivable takes nothing returns nothing
    call CCO_Log("revivable " + CCO_Name(GetTriggerUnit()))
endfunction

function CCO_Event takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), e, null)
    call TriggerAddAction(t, c)
endfunction

function CCO_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= cco_n
        if cco_unit[i] != null and GetUnitTypeId(cco_unit[i]) == 0 then
            call CCO_Log("gone " + cco_name[i])
            set cco_unit[i] = null
        endif
        set i = i + 1
    endloop
endfunction

function CCO_Suspend takes integer n, boolean flag returns nothing
    call UnitSuspendDecay(cco_s[n], flag)
endfunction

function CCO_At2 takes nothing returns nothing
    call KillUnit(cco_s[4])
    call CCO_Suspend(10, true)
endfunction

function CCO_Hidden takes nothing returns nothing
    call CCO_Log("hidden s6" + CCO_Bool(IsUnitHidden(cco_s[6]), "yes"))
endfunction

function CCO_At8 takes nothing returns nothing
    call CCO_Suspend(2, true)
endfunction

function CCO_At20 takes nothing returns nothing
    call CCO_Log("resume")
    call CCO_Suspend(1, false)
    call CCO_Suspend(2, false)
    call CCO_Suspend(3, false)
    call CCO_Suspend(5, false)
    call CCO_Suspend(6, false)
    call CCO_Suspend(7, false)
    call CCO_Suspend(10, false)
endfunction

function CCO_At25 takes nothing returns nothing
    call CCO_Suspend(4, false)
endfunction

function CCO_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= cco_n
        if cco_unit[i] != null then
            call CCO_Log("left " + cco_name[i])
        endif
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("create-corpse.txt")
endfunction

function CCO_Spot takes integer n, string name, unit u returns nothing
    set cco_s[n] = CCO_Add(u, name)
endfunction

function CCO_Begin takes nothing returns nothing
    local real x = cco_x
    local real y = cco_y - 800.0
    local unit u
    local location l
    call TimerStart(cco_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function CCO_Poll)
    call CCO_Make(0, 'hfoo', "footman", 45.0)
    call CCO_Make(0, 'ugho', "ghoul", 400.0)
    call CCO_Make(0, 'hgyr', "flyingmachine", -90.0)
    call CCO_Make(0, 'ocat', "demolisher", 0.0)
    call CCO_Make(0, 'uske', "skeleton", 0.0)
    call CCO_Make(0, 'ewsp', "wisp", 0.0)
    call CCO_Make(0, 'Hpal', "paladin", 0.0)
    call CCO_Make(0, 'hhou', "farm", 0.0)
    call CCO_Make(PLAYER_NEUTRAL_AGGRESSIVE, 'nogr', "ogre", 180.0)
    call CCO_Make(PLAYER_NEUTRAL_PASSIVE, 'nshe', "sheep", 180.0)
    call CCO_Make(0, 'zzzz', "unknown", 0.0)
    call CCO_Make(0, 0, "zero", 0.0)
    // On what stands there.
    set u = CreateUnit(Player(0), 'hkni', x, y, 0.0)
    call PauseUnit(u, true)
    call CCO_On("on-knight", x, y)
    call CCO_On("on-corpse-1", x + 200.0, y)
    call CCO_On("on-corpse-2", x + 200.0, y)
    set u = CreateUnit(Player(0), 'hhou', x + 448.0, y, 270.0)
    call CCO_On("on-farm", GetUnitX(u), GetUnitY(u))
    call CCO_On("off-map", GetRectMinX(GetWorldBounds()) - 1000.0, 0.0)
    call CCO_On("off-corner", GetRectMaxX(GetWorldBounds()) + 500.0, GetRectMaxY(GetWorldBounds()) + 700.0)
    set u = CreateUnit(Player(0), 'hfoo', GetRectMinX(GetWorldBounds()) - 1000.0, 0.0, 90.0)
    call CCO_Show(u, "unit-off-map", GetRectMinX(GetWorldBounds()) - 1000.0, 0.0)
    call RemoveUnit(u)
    // Suspended decay.
    set y = y - 300.0
    call CCO_Spot(1, "s1", CreateCorpse(Player(0), 'hfoo', x, y, 0.0))
    call CCO_Spot(2, "s2", CreateCorpse(Player(0), 'hfoo', x + 150.0, y, 0.0))
    call CCO_Spot(3, "s3", CreateUnit(Player(0), 'hfoo', x + 300.0, y, 0.0))
    call CCO_Spot(4, "s4", CreateUnit(Player(0), 'hfoo', x + 450.0, y, 0.0))
    call CCO_Spot(5, "s5", CreateCorpse(Player(0), 'hfoo', x + 600.0, y, 0.0))
    call CCO_Spot(6, "s6", CreateUnit(Player(0), 'Hpal', x + 750.0, y, 0.0))
    call CCO_Spot(7, "s7", CreateUnit(Player(0), 'hhou', x + 960.0, y, 0.0))
    set l = Location(x + 1200.0, y)
    call CCO_Spot(8, "s8", CreatePermanentCorpseLocBJ(bj_CORPSETYPE_FLESH, 'hfoo', Player(0), l, 30.0))
    call MoveLocation(l, x + 1350.0, y)
    call CCO_Spot(9, "s9", CreatePermanentCorpseLocBJ(bj_CORPSETYPE_BONE, 'hfoo', Player(0), l, 30.0))
    call RemoveLocation(l)
    call CCO_Spot(10, "s10", CreateCorpse(Player(0), 'hfoo', x + 1500.0, y, 0.0))
    call CCO_Suspend(1, true)
    call KillUnit(cco_s[3])
    call CCO_Suspend(3, true)
    call CCO_Suspend(4, true)
    call CCO_Suspend(5, true)
    call CCO_Suspend(5, true)
    call KillUnit(cco_s[6])
    call CCO_Suspend(6, true)
    call KillUnit(cco_s[7])
    call CCO_Suspend(7, true)
    call TimerStart(CreateTimer(), 2.0, false, function CCO_At2)
    call TimerStart(CreateTimer(), 5.5, false, function CCO_Hidden)
    call TimerStart(CreateTimer(), 8.0, false, function CCO_At8)
    call TimerStart(CreateTimer(), 12.0, false, function CCO_Hidden)
    call TimerStart(CreateTimer(), 20.0, false, function CCO_At20)
    call TimerStart(CreateTimer(), 25.0, false, function CCO_At25)
    call TimerStart(CreateTimer(), 60.0, false, function CCO_End)
    set u = null
    set l = null
endfunction

function CCO_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    set cco_clock = CreateTimer()
    set cco_x = -4400.0
    set cco_y = -2500.0
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function CCO_RemoveOne)
    call DestroyGroup(g)
    call CCO_Event(EVENT_PLAYER_UNIT_DEATH, function CCO_Death)
    call CCO_Event(EVENT_PLAYER_UNIT_DECAY, function CCO_Decay)
    call CCO_Event(EVENT_PLAYER_HERO_REVIVABLE, function CCO_Revivable)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
    call TimerStart(CreateTimer(), 1.0, false, function CCO_Begin)
endfunction
