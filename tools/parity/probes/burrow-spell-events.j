// PROBE (issue #3272): what cuts a Burrow's Battle Stations and Stand Down in 1.29.2, and what they cut. The two plain
// casts are in cargo-spell-events.j (cases battle and down). The map's own units go first; the Burrow stands in the
// middle of the case with a Peon aboard or 300 beside it. Every line has t, the hundredths of a second since the
// case's order, then
//   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST: the unit, the ability's rawcode, GetSpellTargetUnit and
//     GetUnitCurrentOrder of the unit
//   o, p, t: an order event without a target, at a point and at a target, and the unit's current order
//   L a unit was loaded, a an attack on the Footman, d a death
//   back when a native that gave an order returns, with its answer, the Burrow's order and how many Peons are aboard
// Cases: Bse_Title. "x" cases give "stop" in the EFFECT trigger, the others a second order 0.2 s after the first. In
// "boards" there is no cast: a second Peon goes aboard while the Burrow shoots, which shortens its running cooldown.
// Run: tools/oww.py parity burrow-spell-events --ensure --timeout 300
//
// globals
//     integer bse_case = -1
//     integer bse_step = 0
//     unit bse_bur = null
//     unit array bse_peon
//     unit bse_foe = null
//     real bse_x = 0.0
//     real bse_y = 0.0
//     timer bse_clock = null
//     timer bse_wait = null
//     boolean bse_quiet = true
// endglobals

function Bse_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(bse_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Bse_Name takes unit u returns string
    if u == null then
        return "none"
    elseif u == bse_bur then
        return "burrow"
    elseif u == bse_foe then
        return "foe"
    elseif u == bse_peon[0] then
        return "peon0"
    elseif u == bse_peon[1] then
        return "peon1"
    endif
    return "other"
endfunction

function Bse_Order takes nothing returns nothing
    local string s = "o "
    if bse_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Bse_Log(s + Bse_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()) + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
endfunction

function Bse_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    local string spell = " Astd"
    if bse_quiet then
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
    if GetSpellAbilityId() == 'Abtl' then
        set spell = " Abtl"
    elseif GetSpellAbilityId() != 'Astd' then
        set spell = " " + I2S(GetSpellAbilityId())
    endif
    call Bse_Log(s + Bse_Name(GetTriggerUnit()) + spell + " at " + Bse_Name(GetSpellTargetUnit()) + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    if bse_case <= 1 and e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        call IssueImmediateOrder(GetTriggerUnit(), "stop")
        call Bse_Log("cut")
    endif
    set e = null
endfunction

function Bse_Loaded takes nothing returns nothing
    if not bse_quiet then
        call Bse_Log("L " + Bse_Name(GetLoadedUnit()))
    endif
endfunction

function Bse_Attacked takes nothing returns nothing
    if not bse_quiet then
        call Bse_Log("a " + Bse_Name(GetTriggerUnit()) + " by " + Bse_Name(GetAttacker()))
    endif
endfunction

function Bse_Death takes nothing returns nothing
    if not bse_quiet then
        call Bse_Log("d " + Bse_Name(GetTriggerUnit()))
    endif
endfunction

function Bse_On takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Bse_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// A Peon aboard is in no rect, and a removed Burrow lets it out alive.
function Bse_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call RemoveUnit(bse_peon[0])
    call RemoveUnit(bse_peon[1])
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Bse_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Bse_Title takes integer i returns string
    if i < 8 then
        return SubString("xbattle xdown   stop    down    again   dagain  dies    removed ", i * 8, i * 8 + 8)
    endif
    return SubString("fights  boards  empty   nobody  attack  dattack downbat dfights ", (i - 8) * 8, (i - 8) * 8 + 8)
endfunction

function Bse_Aboard takes nothing returns string
    local integer n = 0
    if IsUnitInTransport(bse_peon[0], bse_bur) then
        set n = n + 1
    endif
    if IsUnitInTransport(bse_peon[1], bse_bur) then
        set n = n + 1
    endif
    return " now " + I2S(GetUnitCurrentOrder(bse_bur)) + " aboard " + I2S(n)
endfunction

function Bse_Back takes boolean ok returns nothing
    if ok then
        call Bse_Log("back true" + Bse_Aboard())
    else
        call Bse_Log("back false" + Bse_Aboard())
    endif
endfunction

// Whether the case begins with Peon 0 aboard, and with a Footman of the creeps' to shoot at.
function Bse_Loads takes integer i returns boolean
    return i == 1 or i == 3 or i == 5 or i == 8 or i == 9 or i >= 11
endfunction

function Bse_Foe takes integer i returns boolean
    return i == 8 or i == 9 or i == 12 or i == 13 or i == 15
endfunction

function Bse_Scene takes integer i returns real
    set bse_foe = null
    set bse_peon[1] = null
    set bse_bur = CreateUnit(Player(0), 'otrb', bse_x, bse_y, 270.0)
    set bse_peon[0] = CreateUnit(Player(0), 'opeo', bse_x + 300.0, bse_y, 180.0)
    if Bse_Loads(i) then
        call IssueTargetOrder(bse_peon[0], "smart", bse_bur)
        return 3.0
    endif
    return 1.0
endfunction

// The second Peon and the Footman come once the first is aboard.
function Bse_Late takes integer i returns nothing
    if i != 11 and i != 10 then
        set bse_peon[1] = CreateUnit(Player(0), 'opeo', bse_x + 500.0, bse_y, 180.0)
    endif
    if i == 10 then
        call RemoveUnit(bse_peon[0])
        set bse_peon[0] = null
    endif
    if Bse_Foe(i) then
        set bse_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', bse_x - 400.0, bse_y, 0.0)
        call PauseUnit(bse_foe, true)
    endif
    if i == 8 or i == 9 or i == 15 then
        call IssueTargetOrder(bse_bur, "attack", bse_foe)
    endif
endfunction

function Bse_First takes integer i returns nothing
    if i == 1 or i == 5 or i == 10 or i == 13 or i == 14 or i == 15 then
        call Bse_Back(IssueImmediateOrder(bse_bur, "standdown"))
    elseif i == 9 then
        call Bse_Back(IssueTargetOrder(bse_peon[1], "smart", bse_bur))
    else
        call Bse_Back(IssueImmediateOrder(bse_bur, "battlestations"))
    endif
endfunction

function Bse_Second takes integer i returns nothing
    if i == 2 then
        call Bse_Back(IssueImmediateOrder(bse_bur, "stop"))
    elseif i == 3 or i == 5 then
        call Bse_Back(IssueImmediateOrder(bse_bur, "standdown"))
    elseif i == 4 then
        set bse_foe = CreateUnit(Player(0), 'opeo', bse_x - 500.0, bse_y, 0.0)
        call Bse_Back(IssueImmediateOrder(bse_bur, "battlestations"))
    elseif i == 14 then
        call Bse_Back(IssueImmediateOrder(bse_bur, "battlestations"))
    elseif i == 6 then
        call KillUnit(bse_bur)
        call Bse_Log("killed")
    elseif i == 7 then
        call RemoveUnit(bse_bur)
        call Bse_Log("gone")
    elseif i == 12 or i == 13 then
        call Bse_Back(IssueTargetOrder(bse_bur, "attack", bse_foe))
    else
        call Bse_Log("look" + Bse_Aboard())
    endif
endfunction

function Bse_Next takes nothing returns nothing
    local real wait = 3.0
    if bse_case >= 0 and bse_step == 0 then
        call Bse_Late(bse_case)
        set wait = 1.0
    elseif bse_case >= 0 and bse_step == 1 then
        set bse_quiet = false
        call TimerStart(bse_clock, 1000.0, false, null)
        call Bse_First(bse_case)
        set wait = 0.2
    elseif bse_case >= 0 and bse_step == 2 then
        call Bse_Second(bse_case)
    else
        if bse_case >= 0 then
            call Bse_Log("end" + Bse_Aboard())
        endif
        set bse_quiet = true
        call Bse_Clear()
        set bse_case = bse_case + 1
        set bse_step = -1
        if bse_case > 15 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("burrowspellevents.txt")
            return
        endif
        call Preload("PROBE case " + I2S(bse_case) + " " + Bse_Title(bse_case))
        call TimerStart(bse_clock, 1000.0, false, null)
        set wait = Bse_Scene(bse_case)
    endif
    set bse_step = bse_step + 1
    call TimerStart(bse_wait, wait, false, function Bse_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set bse_clock = CreateTimer()
    set bse_wait = CreateTimer()
    set bse_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set bse_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, function Bse_Order)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Bse_Order)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Bse_Order)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Bse_Spell)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, function Bse_Spell)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Bse_Spell)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, function Bse_Spell)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Bse_Spell)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_LOADED, function Bse_Loaded)
    call Bse_On(Player(0), EVENT_PLAYER_UNIT_DEATH, function Bse_Death)
    call Bse_On(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, function Bse_Attacked)
    call Bse_Next()
endfunction
