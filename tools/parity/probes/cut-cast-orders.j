// PROBE (issue #3278): when 1.29.2 raises the SPELL_ENDCAST of a cast that an order cuts, and what the caster's current
// order reads then. A Mountain King orders Storm Bolt at a Footman; a second order follows 0.2 s later, in the cast
// point ("point"), or 0.65 s later, in the backswing ("back"). In "chan" it is an Archmage's Blizzard, cut 1 s into its
// channel, and Water Elemental stands in for Thunder Clap. The map's own units go first. Every line has t, the
// hundredths of a second since the case's order, then
//   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST: the ability's rawcode, GetSpellTargetUnit and the caster's
//     GetUnitCurrentOrder
//   o, p, t: an order event without a target, at a point and at a target, and the caster's current order
//   d the Mountain King's death
//   back when a native that gave an order returns, with its answer and the current order
//   look the current order 0.1 s after the second order
// Cases: Cco_Title for the second order, each with "point", "back" and "chan". "same" orders the spell at the same
// Footman again, "other" at another one, "bare" without a target, "unknown" is an order of a spell the hero lacks.
// Run: tools/oww.py parity cut-cast-orders --ensure --timeout 300
//
// globals
//     integer cco_case = -1
//     integer cco_step = 0
//     unit cco_a = null
//     unit cco_foe = null
//     unit cco_other = null
//     unit cco_friend = null
//     real cco_x = 0.0
//     real cco_y = 0.0
//     timer cco_clock = null
//     timer cco_wait = null
//     boolean cco_quiet = true
// endglobals

function Cco_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(cco_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Cco_Now takes nothing returns string
    return " now " + I2S(GetUnitCurrentOrder(cco_a))
endfunction

function Cco_Name takes unit u returns string
    if u == null then
        return "none"
    elseif u == cco_a then
        return "self"
    elseif u == cco_foe then
        return "foe"
    elseif u == cco_other then
        return "other"
    elseif u == cco_friend then
        return "friend"
    endif
    return "?"
endfunction

function Cco_Order takes nothing returns nothing
    local string s = "o "
    if cco_quiet or GetTriggerUnit() != cco_a then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Cco_Log(s + I2S(GetIssuedOrderId()) + Cco_Now())
endfunction

function Cco_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    local string spell = "AHtb"
    if cco_quiet then
        set e = null
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "c "
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "s "
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "e "
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "f "
    endif
    if GetSpellAbilityId() == 'AHtc' then
        set spell = "AHtc"
    elseif GetSpellAbilityId() == 'AHav' then
        set spell = "AHav"
    elseif GetSpellAbilityId() == 'AHbz' then
        set spell = "AHbz"
    elseif GetSpellAbilityId() == 'AHwe' then
        set spell = "AHwe"
    endif
    call Cco_Log(s + spell + " at " + Cco_Name(GetSpellTargetUnit()) + Cco_Now())
    set e = null
endfunction

function Cco_Death takes nothing returns nothing
    if not cco_quiet and GetTriggerUnit() == cco_a then
        call Cco_Log("d" + Cco_Now())
    endif
endfunction

function Cco_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Cco_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Cco_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Cco_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Cco_Title takes integer i returns string
    if i < 8 then
        return SubString("stop    hold    move    smart   attack  patrol  fight   follow  ", i * 8, i * 8 + 8)
    endif
    return SubString("clap    avatar  same    other   bare    unknown kill    remove  ", (i - 8) * 8, (i - 8) * 8 + 8)
endfunction

function Cco_Back takes boolean ok returns nothing
    if ok then
        call Cco_Log("back true" + Cco_Now())
    else
        call Cco_Log("back false" + Cco_Now())
    endif
endfunction

// Whether the case cuts Blizzard's channel.
function Cco_Chan takes nothing returns boolean
    return cco_case - cco_case / 3 * 3 == 2
endfunction

function Cco_Cast takes unit at returns nothing
    if Cco_Chan() then
        call Cco_Back(IssuePointOrder(cco_a, "blizzard", GetUnitX(at), GetUnitY(at)))
    else
        call Cco_Back(IssueTargetOrder(cco_a, "thunderbolt", at))
    endif
endfunction

function Cco_Scene takes nothing returns nothing
    if Cco_Chan() then
        set cco_a = CreateUnit(Player(0), 'Hamg', cco_x, cco_y, 0.0)
    else
        set cco_a = CreateUnit(Player(0), 'Hmkg', cco_x, cco_y, 0.0)
    endif
    call SetHeroLevel(cco_a, 6, false)
    call SelectHeroSkill(cco_a, 'AHbz')
    call SelectHeroSkill(cco_a, 'AHwe')
    call SelectHeroSkill(cco_a, 'AHtb')
    call SelectHeroSkill(cco_a, 'AHtc')
    call SelectHeroSkill(cco_a, 'AHav')
    call SetUnitState(cco_a, UNIT_STATE_MANA, GetUnitState(cco_a, UNIT_STATE_MAX_MANA))
    set cco_friend = CreateUnit(Player(0), 'hfoo', cco_x, cco_y - 400.0, 0.0)
endfunction

function Cco_First takes nothing returns nothing
    set cco_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', cco_x + 350.0, cco_y, 180.0)
    set cco_other = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', cco_x + 350.0, cco_y + 150.0, 180.0)
    call PauseUnit(cco_foe, true)
    call PauseUnit(cco_other, true)
    call Cco_Cast(cco_foe)
endfunction

function Cco_Second takes integer i returns nothing
    if i == 0 then
        call Cco_Back(IssueImmediateOrder(cco_a, "stop"))
    elseif i == 1 then
        call Cco_Back(IssueImmediateOrder(cco_a, "holdposition"))
    elseif i == 2 then
        call Cco_Back(IssuePointOrder(cco_a, "move", cco_x - 300.0, cco_y))
    elseif i == 3 then
        call Cco_Back(IssuePointOrder(cco_a, "smart", cco_x - 300.0, cco_y))
    elseif i == 4 then
        call Cco_Back(IssuePointOrder(cco_a, "attack", cco_x - 300.0, cco_y))
    elseif i == 5 then
        call Cco_Back(IssuePointOrder(cco_a, "patrol", cco_x - 300.0, cco_y))
    elseif i == 6 then
        call Cco_Back(IssueTargetOrder(cco_a, "attack", cco_foe))
    elseif i == 7 then
        call Cco_Back(IssueTargetOrder(cco_a, "move", cco_friend))
    elseif i == 8 and Cco_Chan() then
        call Cco_Back(IssueImmediateOrder(cco_a, "waterelemental"))
    elseif i == 8 then
        call Cco_Back(IssueImmediateOrder(cco_a, "thunderclap"))
    elseif i == 9 then
        call Cco_Back(IssueImmediateOrder(cco_a, "avatar"))
    elseif i == 10 then
        call Cco_Cast(cco_foe)
    elseif i == 11 then
        call Cco_Cast(cco_other)
    elseif i == 12 and Cco_Chan() then
        call Cco_Back(IssueImmediateOrder(cco_a, "blizzard"))
    elseif i == 12 then
        call Cco_Back(IssueImmediateOrder(cco_a, "thunderbolt"))
    elseif i == 13 then
        call Cco_Back(IssueImmediateOrder(cco_a, "divineshield"))
    elseif i == 14 then
        call KillUnit(cco_a)
        call Cco_Log("killed" + Cco_Now())
    else
        call RemoveUnit(cco_a)
        call Cco_Log("gone" + Cco_Now())
    endif
endfunction

function Cco_Next takes nothing returns nothing
    local integer order = cco_case / 3
    local integer phase = cco_case - order * 3
    local string name = " point "
    local real wait = 1.0
    if cco_case >= 0 and cco_step == 0 then
        set cco_quiet = false
        call TimerStart(cco_clock, 1000.0, false, null)
        call Cco_First()
        set wait = 0.2
        if phase == 1 then
            set wait = 0.65
        elseif phase == 2 then
            set wait = 1.3
        endif
    elseif cco_case >= 0 and cco_step == 1 then
        call Cco_Second(order)
        set wait = 0.1
    elseif cco_case >= 0 and cco_step == 2 then
        call Cco_Log("look" + Cco_Now())
    else
        set cco_quiet = true
        call Cco_Clear()
        set cco_case = cco_case + 1
        set cco_step = -1
        if cco_case > 47 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("cutcastorders.txt")
            return
        endif
        set phase = cco_case - cco_case / 3 * 3
        if phase == 1 then
            set name = " back "
        elseif phase == 2 then
            set name = " chan "
        endif
        call Preload("PROBE case " + I2S(cco_case) + name + Cco_Title(cco_case / 3))
        call TimerStart(cco_clock, 1000.0, false, null)
        call Cco_Scene()
    endif
    set cco_step = cco_step + 1
    call TimerStart(cco_wait, wait, false, function Cco_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set cco_clock = CreateTimer()
    set cco_wait = CreateTimer()
    set cco_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set cco_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Cco_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Cco_Order)
    call Cco_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Cco_Order)
    call Cco_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Cco_Order)
    call Cco_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Cco_Spell)
    call Cco_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Cco_Spell)
    call Cco_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Cco_Spell)
    call Cco_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Cco_Spell)
    call Cco_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Cco_Spell)
    call Cco_On(EVENT_PLAYER_UNIT_DEATH, function Cco_Death)
    call Cco_Next()
endfunction
