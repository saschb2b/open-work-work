// PROBE (issue #3278): what 1.29.2 does with a spell's order given again while the caster is still at that spell. In
// cut-cast-orders.j a second Storm Bolt in the first one's cast point was taken without an event and the first went on,
// even at another target. Here the same order comes while the caster walks to its target, while it turns, in the cast
// point, in the backswing and in a channel, for spells at a unit, at a point and without a target. The map's own units
// go first. Every line has t, the hundredths of a second since the case's order, then
//   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST: GetSpellTargetUnit, GetSpellTargetX and Y from the case's middle
//     and the caster's GetUnitCurrentOrder
//   o, p, t: an order event without a target, at a point and at a target, and the caster's current order
//   back when a native that gave an order returns, with its answer and the current order
// Cases: Rco_Title. "bolt" is Storm Bolt, "clap" Thunder Clap, "wave" Shockwave, "bliz" Blizzard, "invis" Invisibility,
// "disp" Dispel Magic. Then the phase of the second order and whether it names the same target ("s") or another ("o").
// Invisibility and Dispel Magic have no cooldown. "blizready" resets Blizzard's cooldown before the second order.
// Run: tools/oww.py parity recast-orders --ensure --timeout 300
//
// globals
//     integer rco_case = -1
//     integer rco_step = 0
//     unit rco_a = null
//     unit rco_one = null
//     unit rco_two = null
//     real rco_x = 0.0
//     real rco_y = 0.0
//     timer rco_clock = null
//     timer rco_wait = null
//     boolean rco_quiet = true
// endglobals

function Rco_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(rco_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Rco_Now takes nothing returns string
    return " now " + I2S(GetUnitCurrentOrder(rco_a))
endfunction

function Rco_Name takes unit u returns string
    if u == null then
        return "none"
    elseif u == rco_a then
        return "self"
    elseif u == rco_one then
        return "one"
    elseif u == rco_two then
        return "two"
    endif
    return "?"
endfunction

function Rco_Order takes nothing returns nothing
    local string s = "o "
    if rco_quiet or GetTriggerUnit() != rco_a then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Rco_Log(s + I2S(GetIssuedOrderId()) + Rco_Now())
endfunction

function Rco_At takes real x, real y returns string
    if x == 0.0 and y == 0.0 then
        return " 0,0"
    endif
    return " " + I2S(R2I(x - rco_x)) + "," + I2S(R2I(y - rco_y))
endfunction

function Rco_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    if rco_quiet then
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
    call Rco_Log(s + Rco_Name(GetSpellTargetUnit()) + Rco_At(GetSpellTargetX(), GetSpellTargetY()) + Rco_Now())
    set e = null
endfunction

function Rco_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Rco_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Rco_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rco_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Rco_Title takes integer i returns string
    if i < 6 then
        return SubString("boltwalks boltwalko boltturns boltturno clappoint clapback  ", i * 10, i * 10 + 10)
    elseif i < 12 then
        return SubString("wavepoints wavepointo wavebacko  blizpoints blizpointo blizchano  ", (i - 6) * 11, (i - 6) * 11 + 11)
    endif
    return SubString("blizreadyo  invispoints invispointo invisbacks  invisbacko  disppointo  dispbacks   dispbacko   ", (i - 12) * 12, (i - 12) * 12 + 12)
endfunction

function Rco_Back takes boolean ok returns nothing
    if ok then
        call Rco_Log("back true" + Rco_Now())
    else
        call Rco_Log("back false" + Rco_Now())
    endif
endfunction

// Whether the second order names the first one's target again.
function Rco_Same takes integer i returns boolean
    return i == 0 or i == 2 or i == 6 or i == 9 or i == 13 or i == 15 or i == 18
endfunction

function Rco_Unit takes integer i returns integer
    if i < 6 then
        return 'Hmkg'
    elseif i < 9 then
        return 'Otch'
    elseif i < 13 then
        return 'Hamg'
    elseif i < 17 then
        return 'hsor'
    endif
    return 'hmpr'
endfunction

function Rco_Scene takes integer i returns nothing
    local player foes = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local real reach = 250.0
    local real facing = 0.0
    if i < 2 then
        set reach = 1100.0
    elseif i < 4 then
        set facing = 180.0
    endif
    if i >= 13 and i < 17 then
        set foes = Player(0)
    endif
    set rco_a = CreateUnit(Player(0), Rco_Unit(i), rco_x, rco_y, facing)
    if i < 13 then
        call SetHeroLevel(rco_a, 6, false)
        call SelectHeroSkill(rco_a, 'AHtb')
        call SelectHeroSkill(rco_a, 'AHtc')
        call SelectHeroSkill(rco_a, 'AOsh')
        call SelectHeroSkill(rco_a, 'AHbz')
    else
        call SetPlayerTechResearched(Player(0), 'Rhst', 2)
        call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    endif
    call SetUnitState(rco_a, UNIT_STATE_MANA, GetUnitState(rco_a, UNIT_STATE_MAX_MANA))
    set rco_one = CreateUnit(foes, 'hfoo', rco_x + reach, rco_y, 180.0)
    set rco_two = CreateUnit(foes, 'hfoo', rco_x + reach, rco_y + 120.0, 180.0)
    call PauseUnit(rco_one, true)
    call PauseUnit(rco_two, true)
    set foes = null
endfunction

function Rco_Give takes integer i, unit at returns nothing
    if i < 4 then
        call Rco_Back(IssueTargetOrder(rco_a, "thunderbolt", at))
    elseif i < 6 then
        call Rco_Back(IssueImmediateOrder(rco_a, "thunderclap"))
    elseif i < 9 then
        call Rco_Back(IssuePointOrder(rco_a, "shockwave", GetUnitX(at), GetUnitY(at)))
    elseif i < 13 then
        call Rco_Back(IssuePointOrder(rco_a, "blizzard", GetUnitX(at), GetUnitY(at)))
    elseif i < 17 then
        call Rco_Back(IssueTargetOrder(rco_a, "invisibility", at))
    else
        call Rco_Back(IssuePointOrder(rco_a, "dispel", GetUnitX(at), GetUnitY(at)))
    endif
endfunction

function Rco_Delay takes integer i returns real
    if i < 2 then
        return 0.5
    elseif i < 4 then
        return 0.05
    elseif i == 5 or i == 8 or i == 11 or i == 12 or i == 15 or i == 16 or i >= 18 then
        return 0.75
    endif
    return 0.2
endfunction

function Rco_Next takes nothing returns nothing
    local real wait = 0.5
    if rco_case >= 0 and rco_step == 0 then
        set rco_quiet = false
        call TimerStart(rco_clock, 1000.0, false, null)
        call Rco_Give(rco_case, rco_one)
        set wait = Rco_Delay(rco_case)
    elseif rco_case >= 0 and rco_step == 1 then
        if rco_case == 12 then
            call UnitResetCooldown(rco_a)
        endif
        if Rco_Same(rco_case) then
            call Rco_Give(rco_case, rco_one)
        else
            call Rco_Give(rco_case, rco_two)
        endif
        set wait = 3.0
    else
        set rco_quiet = true
        call Rco_Clear()
        set rco_case = rco_case + 1
        set rco_step = -1
        if rco_case > 19 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("recastorders.txt")
            return
        endif
        call Preload("PROBE case " + I2S(rco_case) + " " + Rco_Title(rco_case))
        call TimerStart(rco_clock, 1000.0, false, null)
        call Rco_Scene(rco_case)
        // Long enough to stand ready, too short for the caster to turn to a foe it sees.
        set wait = 0.05
    endif
    set rco_step = rco_step + 1
    call TimerStart(rco_wait, wait, false, function Rco_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set rco_clock = CreateTimer()
    set rco_wait = CreateTimer()
    set rco_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set rco_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Rco_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Rco_Order)
    call Rco_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Rco_Order)
    call Rco_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Rco_Order)
    call Rco_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Rco_Spell)
    call Rco_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Rco_Spell)
    call Rco_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Rco_Spell)
    call Rco_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Rco_Spell)
    call Rco_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Rco_Spell)
    call Rco_Next()
endfunction
