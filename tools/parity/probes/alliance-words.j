// #2931: which alliance flags decide the target words enemy, friend, ally, player and neutral. Lost Temple's creeps are
// removed first. One state each 4 s in the open south-west: the flags Player 0 and the target's owner give each other, one
// digit of "flags" for each of PASSIVE, HELP_REQUEST, HELP_RESPONSE, SHARED_XP, SHARED_SPELLS, SHARED_VISION and
// SHARED_CONTROL ("0>1 1>0"), or a neutral owner.
// "PROBE order" rows: whether each order at the owner's Footman 1000 away is taken, and the order the unit has then.
// "PROBE area" rows 2 s later: what hit another of its Footmen ("ability amount" each), the buffs it has, and whether an
// idle Footman of Player 0 went for a third one 250 away. "PROBE is" rows: IsUnitEnemy, IsUnitAlly, IsPlayerAlly.
// globals
//     integer aw_state = 0
//     string aw_name = ""
//     string aw_row = ""
//     string aw_hits = ""
//     player aw_owner = null
//     unit aw_aim = null
//     unit aw_near = null
//     unit aw_idle = null
//     group aw_all = null
//     trigger aw_trigger = null
// endglobals

function AW_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function AW_Unit takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, x, y, 0.0)
    call GroupAddUnit(aw_all, u)
    call SetUnitState(u, UNIT_STATE_MANA, 500.0)
    return u
endfunction

// A caster of Player 0 west of the target, and whether it takes the order.
function AW_Order takes string name, integer id, integer spell, string order, unit target returns nothing
    local unit u = AW_Unit(Player(0), id, -2700.0, -3000.0)
    local boolean ok
    call UnitRemoveAbility(u, 'Aatk')
    if IsUnitType(u, UNIT_TYPE_HERO) then
        call SelectHeroSkill(u, spell)
    else
        call UnitAddAbility(u, spell)
    endif
    set ok = IssueTargetOrder(u, order, target)
    set aw_row = aw_row + " " + name + "=" + AW_Bool(ok)
    call RemoveUnit(u)
    set u = null
endfunction

function AW_Weapon takes string name, string order returns nothing
    local unit u = AW_Unit(Player(0), 'hfoo', -2700.0, -3000.0)
    local boolean ok = IssueTargetOrder(u, order, aw_aim)
    set aw_row = aw_row + " " + name + "=" + AW_Bool(ok) + "," + I2S(GetUnitCurrentOrder(u))
    call RemoveUnit(u)
    set u = null
endfunction

function AW_Hit takes nothing returns nothing
    set aw_hits = aw_hits + " " + GetUnitName(GetEventDamageSource()) + " " + R2SW(GetEventDamage(), 1, 0)
endfunction

function AW_Buff takes string name, integer buff returns nothing
    if GetUnitAbilityLevel(aw_near, buff) > 0 then
        set aw_hits = aw_hits + " " + name
    endif
endfunction

function AW_Late takes nothing returns nothing
    call AW_Buff("Devotion", 'BHad')
    call Preload("PROBE area " + aw_name + aw_hits + " | went " + AW_Bool(GetUnitX(aw_idle) > -1880.0))
    call DestroyTimer(GetExpiredTimer())
endfunction

function AW_Now takes nothing returns nothing
    local unit u
    set aw_row = ""
    call AW_Order("StormBolt", 'Hmkg', 'AHtb', "thunderbolt", aw_aim)
    call AW_Order("Slow", 'hsor', 'Aslo', "slow", aw_aim)
    call AW_Order("InnerFire", 'hmpr', 'Ainf', "innerfire", aw_aim)
    call AW_Order("HealingWave", 'Oshd', 'AOhw', "healingwave", aw_aim)
    call AW_Order("HolyLight", 'Hpal', 'AHhb', "holybolt", aw_aim)
    call AW_Order("LightningShield", 'oshm', 'Alsh', "lightningshield", aw_aim)
    call AW_Order("Kaboom", 'ngsp', 'Asds', "selfdestruct", aw_aim)
    call AW_Weapon("attack", "attack")
    call AW_Weapon("smart", "smart")
    call Preload("PROBE order " + aw_name + aw_row)
    call Preload("PROBE is " + aw_name + " " + AW_Bool(IsUnitEnemy(aw_aim, Player(0))) + AW_Bool(IsUnitAlly(aw_aim, Player(0))) + AW_Bool(IsPlayerAlly(Player(0), aw_owner)) + AW_Bool(IsPlayerAlly(aw_owner, Player(0))))
    set u = AW_Unit(Player(0), 'Hmkg', -2600.0, -2500.0)
    call UnitRemoveAbility(u, 'Aatk')
    call SelectHeroSkill(u, 'AHtc')
    call IssueImmediateOrder(u, "thunderclap")
    set u = AW_Unit(Player(0), 'Ewrd', -2700.0, -2400.0)
    call UnitRemoveAbility(u, 'Aatk')
    call SelectHeroSkill(u, 'AEfk')
    call IssueImmediateOrder(u, "fanofknives")
    set u = AW_Unit(Player(0), 'Otch', -2800.0, -2500.0)
    call UnitRemoveAbility(u, 'Aatk')
    call SelectHeroSkill(u, 'AOws')
    call IssueImmediateOrder(u, "stomp")
    set u = AW_Unit(Player(0), 'Hpal', -2700.0, -2600.0)
    call UnitRemoveAbility(u, 'Aatk')
    call SelectHeroSkill(u, 'AHad')
    set aw_idle = AW_Unit(Player(0), 'hfoo', -1900.0, -2700.0)
    call TimerStart(GetExpiredTimer(), 2.5, false, function AW_Late)
    set u = null
endfunction

function AW_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// The first seven alliance flags as the decimal digits of a number, PASSIVE first.
function AW_Give takes player from, player to, integer flags returns nothing
    local integer i = 6
    loop
        exitwhen i < 0
        call SetPlayerAlliance(from, to, ConvertAllianceType(i), flags - (flags / 10) * 10 == 1)
        set flags = flags / 10
        set i = i - 1
    endloop
endfunction

function AW_State takes player owner, integer give, integer get returns nothing
    local real x
    local integer i = 0
    call ForGroup(aw_all, function AW_Clear)
    call GroupClear(aw_all)
    set aw_owner = owner
    if owner == Player(1) then
        call AW_Give(Player(0), Player(1), give)
        call AW_Give(Player(1), Player(0), get)
        set aw_name = I2S(10000000 + give) + ">" + I2S(10000000 + get)
        set aw_name = SubString(aw_name, 1, 8) + " " + SubString(aw_name, 10, 17)
    else
        set aw_name = "player " + I2S(GetPlayerId(owner))
    endif
    set aw_aim = AW_Unit(owner, 'hfoo', -1700.0, -3000.0)
    call UnitRemoveAbility(aw_aim, 'Aatk')
    call SetUnitState(aw_aim, UNIT_STATE_LIFE, 200.0)
    set aw_near = AW_Unit(owner, 'hfoo', -2700.0, -2500.0)
    call UnitRemoveAbility(aw_near, 'Aatk')
    call UnitRemoveAbility(AW_Unit(owner, 'hfoo', -1650.0, -2700.0), 'Aatk')
    set aw_hits = ""
    if aw_trigger != null then
        call DestroyTrigger(aw_trigger)
    endif
    set aw_trigger = CreateTrigger()
    call TriggerRegisterUnitEvent(aw_trigger, aw_near, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(aw_trigger, function AW_Hit)
    call TimerStart(CreateTimer(), 0.5, false, function AW_Now)
endfunction

function AW_Next takes nothing returns nothing
    local integer n = aw_state
    set aw_state = n + 1
    if n == 0 then
        call AW_State(Player(1), 0, 0)
    elseif n == 1 then
        call AW_State(Player(1), 1000000, 1000000)
    elseif n == 2 then
        call AW_State(Player(1), 1000000, 0)
    elseif n == 3 then
        call AW_State(Player(1), 0, 1000000)
    elseif n == 4 then
        call AW_State(Player(1), 1100000, 1100000)
    elseif n == 5 then
        call AW_State(Player(1), 1010000, 1010000)
    elseif n == 6 then
        call AW_State(Player(1), 1001000, 1001000)
    elseif n == 7 then
        call AW_State(Player(1), 1000100, 1000100)
    elseif n == 8 then
        call AW_State(Player(1), 1000010, 1000010)
    elseif n == 9 then
        call AW_State(Player(1), 1000001, 1000001)
    elseif n == 10 then
        call AW_State(Player(1), 1111100, 1111100)
    elseif n == 11 then
        call AW_State(Player(1), 1111110, 1111110)
    elseif n == 12 then
        call AW_State(Player(1), 1111100, 1000000)
    elseif n == 13 then
        call AW_State(Player(1), 1000000, 1111100)
    elseif n == 14 then
        call AW_State(Player(1), 111100, 111100)
    elseif n == 15 then
        call AW_State(Player(1), 10, 10)
    elseif n == 16 then
        call AW_State(Player(1), 1110000, 1110000)
    elseif n == 17 then
        call AW_State(Player(1), 1101100, 1011100)
    elseif n == 18 then
        call AW_State(Player(1), 1011100, 1101100)
    elseif n == 19 then
        call AW_State(Player(1), 1111000, 1111000)
    elseif n == 20 then
        call AW_State(Player(PLAYER_NEUTRAL_PASSIVE), 0, 0)
    elseif n == 21 then
        call AW_State(Player(PLAYER_NEUTRAL_AGGRESSIVE), 0, 0)
    elseif n == 22 then
        call AW_State(Player(0), 0, 0)
    else
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("alliance-words.txt")
    endif
endfunction

function AW_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    set aw_all = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(0), 'Rost', 2)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function AW_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 4.0, true, function AW_Next)
endfunction
