//===========================================================================
// PROBE (#3199): which orders 1.29.2 issues for a unit that goes out of play or is switched off, after silent-events.j
// showed "undefend" (852056) for a Footman. One unit a case, named by its kind and what is done to it.
//   kinds    F Footman, D the same with Defend on, G Grunt given Defend, H the same with Defend permanent (TODO: hide it
//            with SetPlayerAbilityAvailable as unit indexing libraries do; Udf_Hide comes when all units are gone), I Demon Hunter with Immolation on, J with it off, M Naga Sea Witch with Mana
//            Shield on, P Priest, B Druid of the Claw given a permanent Defend, C one that is not, Z Paladin with Defend
//   actions  k KillUnit, then RemoveUnit; r RemoveUnit; o SetUnitOwner; p PauseUnit and back; h ShowUnit and back;
//            a UnitRemoveAbility, UnitAddAbility, RemoveUnit; n KillUnit and left to decay; x exploded; d killed by
//            damage; t timed life; w KillUnit and RemoveUnit; m bear form and back; v killed and revived; s the order
//            "undefend" from the script; e made and nothing else
// A row: the case, the step, "in" the call or the seconds after it, the order or the death, and what the unit reads
// there: ability level, type, life, hidden, dead, owner, user data.
// Run: tools/oww.py parity undefend-events --ensure --timeout 240
//
// globals
//     string udf_cases = "FeFkFrFoFpFhFaFnFxFdFtFwFsDkDrDoDpDhDaDsGkGrGoGpGhGaHeHkHrHoHpHhHaHnHxHwHsIkIrIoIpIhIaJkJrJpMkMrMpMhMaPkPrPpBmBrCmZv"
//     integer udf_count = 0
//     unit array udf_u
//     string array udf_name
//     integer array udf_ability
//     real array udf_at
//     integer array udf_step
//     integer udf_in = -1
//     integer udf_next = 0
//     timer udf_clock = null
//     timer udf_tick = null
// endglobals
//===========================================================================
function Udf_Is takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Udf_Read takes unit u, integer i returns string
    return " level " + I2S(GetUnitAbilityLevel(u, udf_ability[i])) + " type " + UnitId2String(GetUnitTypeId(u)) + " life " + I2S(R2I(GetWidgetLife(u))) + " hidden " + Udf_Is(IsUnitHidden(u)) + " dead " + Udf_Is(IsUnitType(u, UNIT_TYPE_DEAD)) + " owner " + I2S(GetPlayerId(GetOwningPlayer(u))) + " data " + I2S(GetUnitUserData(u))
endfunction

function Udf_Find takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= udf_count
        if udf_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Udf_Row takes unit u, string what returns nothing
    local integer i = Udf_Find(u)
    local string at = "in"
    if i < 0 then
        call Preload("PROBE ?? " + what + " " + GetUnitName(u))
        return
    endif
    if udf_in != i then
        set at = "+" + R2SW(TimerGetElapsed(udf_clock) - udf_at[i], 1, 1)
    endif
    call Preload("PROBE " + udf_name[i] + I2S(udf_step[i]) + " " + at + " " + what + Udf_Read(u, i))
endfunction

function Udf_Order takes nothing returns nothing
    local string s = "o"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t"
    endif
    call Udf_Row(GetTriggerUnit(), s + I2S(GetIssuedOrderId()))
endfunction

function Udf_Death takes nothing returns nothing
    call Udf_Row(GetTriggerUnit(), "death")
endfunction

function Udf_Make takes integer i, real x, real y returns nothing
    local string k = SubString(udf_name[i], 0, 1)
    local integer id = 'hfoo'
    set udf_ability[i] = 'Adef'
    if k == "G" or k == "H" then
        set id = 'ogru'
    elseif k == "I" or k == "J" then
        set id = 'Edem'
        set udf_ability[i] = 'AEim'
    elseif k == "M" then
        set id = 'Hvsh'
        set udf_ability[i] = 'ANms'
    elseif k == "P" then
        set id = 'hmpr'
        set udf_ability[i] = 'Ahea'
    elseif k == "B" or k == "C" then
        set id = 'edoc'
    elseif k == "Z" then
        set id = 'Hpal'
    endif
    set udf_in = i
    set udf_u[i] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitUserData(udf_u[i], 100 + i)
    if id == 'ogru' or id == 'edoc' or id == 'Hpal' then
        call UnitAddAbility(udf_u[i], 'Adef')
    endif
    if k == "H" or k == "B" then
        call UnitMakeAbilityPermanent(udf_u[i], true, 'Adef')
    endif
    if id == 'Edem' or id == 'Hvsh' then
        call SelectHeroSkill(udf_u[i], udf_ability[i])
    endif
    set udf_in = -1
endfunction

function Udf_On takes integer i returns nothing
    local string k = SubString(udf_name[i], 0, 1)
    if k == "D" then
        call IssueImmediateOrder(udf_u[i], "defend")
    elseif k == "I" then
        call IssueImmediateOrder(udf_u[i], "immolation")
    elseif k == "M" then
        call IssueImmediateOrder(udf_u[i], "manashieldon")
    endif
endfunction

// One step of a case, 2.5 s after the one before.
function Udf_Do takes integer i, integer n returns nothing
    local string a = SubString(udf_name[i], 1, 2)
    local unit u = udf_u[i]
    if n == 0 then
        if a == "k" or a == "n" or a == "v" then
            call KillUnit(u)
        elseif a == "r" then
            call RemoveUnit(u)
        elseif a == "o" then
            call SetUnitOwner(u, Player(0), true)
            call Preload("PROBE " + udf_name[i] + " changes")
            call SetUnitOwner(u, Player(5), true)
        elseif a == "p" then
            call PauseUnit(u, true)
        elseif a == "h" then
            call ShowUnit(u, false)
        elseif a == "a" then
            call Preload("PROBE " + udf_name[i] + " removed " + Udf_Is(UnitRemoveAbility(u, udf_ability[i])))
        elseif a == "x" then
            call SetUnitExploded(u, true)
            call KillUnit(u)
        elseif a == "d" then
            call UnitDamageTarget(u, u, 5000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
        elseif a == "t" then
            call UnitApplyTimedLife(u, 'BTLF', 0.5)
        elseif a == "w" then
            call KillUnit(u)
            call RemoveUnit(u)
        elseif a == "m" then
            call Preload("PROBE " + udf_name[i] + " bearform " + Udf_Is(IssueImmediateOrder(u, "bearform")))
        elseif a == "s" then
            call Preload("PROBE " + udf_name[i] + " undefend " + Udf_Is(IssueImmediateOrder(u, "undefend")))
            call Preload("PROBE " + udf_name[i] + " defend " + Udf_Is(IssueImmediateOrder(u, "defend")))
            call Preload("PROBE " + udf_name[i] + " undefend " + Udf_Is(IssueImmediateOrder(u, "undefend")))
        endif
    elseif n == 1 then
        if a == "k" then
            call RemoveUnit(u)
        elseif a == "p" then
            call PauseUnit(u, false)
        elseif a == "h" then
            call ShowUnit(u, true)
        elseif a == "a" then
            call Preload("PROBE " + udf_name[i] + " added " + Udf_Is(UnitAddAbility(u, udf_ability[i])))
        elseif a == "v" then
            call Preload("PROBE " + udf_name[i] + " revived " + Udf_Is(ReviveHero(u, GetUnitX(u), GetUnitY(u), false)))
        endif
    elseif n == 2 then
        if a == "a" or a == "v" or a == "o" or a == "p" or a == "h" then
            call RemoveUnit(u)
        elseif a == "m" then
            call Preload("PROBE " + udf_name[i] + " unbearform " + Udf_Is(IssueImmediateOrder(u, "unbearform")) + " level " + I2S(GetUnitAbilityLevel(u, 'Adef')))
        endif
    elseif n == 3 and a == "m" then
        call RemoveUnit(u)
    endif
    set u = null
endfunction

// Every case's step in turn, one a tick of 0.04 s.
function Udf_Tick takes nothing returns nothing
    local integer n = udf_next / 64
    local integer i = udf_next - n * 64
    set udf_next = udf_next + 1
    if n > 3 then
        return
    endif
    if i < udf_count then
        set udf_step[i] = n + 1
        set udf_at[i] = TimerGetElapsed(udf_clock)
        set udf_in = i
        call Udf_Do(i, n)
        set udf_in = -1
    endif
endfunction

function Udf_Switch takes nothing returns nothing
    local integer i = 0
    call Preload("PROBE switched on")
    loop
        exitwhen i >= udf_count
        set udf_in = i
        call Udf_On(i)
        set i = i + 1
    endloop
    set udf_in = -1
endfunction

function Udf_Begin takes nothing returns nothing
    call SetPlayerAbilityAvailable(Player(0), 'Adef', true)
    call TimerStart(udf_tick, 0.04, true, function Udf_Tick)
endfunction

// The hidden kind once more, all other units being gone: Defend is switched off for the player.
function Udf_Hide takes nothing returns nothing
    call Preload("PROBE hidden off")
    call SetPlayerAbilityAvailable(Player(0), 'Adef', false)
    call Preload("PROBE hidden done")
endfunction

function Udf_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("undefendevents.txt")
endfunction

function Udf_When takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(5), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Udf_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    local real x = GetStartLocationX(0) - 800.0
    local real y = GetStartLocationY(0) - 200.0
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Udf_RemoveOne)
    call DestroyGroup(g)
    call SetPlayerAlliance(Player(0), Player(5), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(5), Player(0), ALLIANCE_PASSIVE, true)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    set udf_clock = CreateTimer()
    set udf_tick = CreateTimer()
    call TimerStart(udf_clock, 1000.0, false, null)
    call Udf_When(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Udf_Order)
    call Udf_When(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Udf_Order)
    call Udf_When(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Udf_Order)
    call Udf_When(EVENT_PLAYER_UNIT_DEATH, function Udf_Death)
    set udf_count = StringLength(udf_cases) / 2
    loop
        exitwhen i >= udf_count
        set udf_name[i] = SubString(udf_cases, i * 2, i * 2 + 2)
        call Udf_Make(i, x + I2R(i - (i / 10) * 10) * 170.0, y + I2R(i / 10) * 130.0)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 1.0, false, function Udf_Switch)
    call TimerStart(CreateTimer(), 2.5, false, function Udf_Begin)
    call TimerStart(CreateTimer(), 20.0, false, function Udf_Hide)
    call TimerStart(CreateTimer(), 110.0, false, function Udf_End)
    set g = null
endfunction
