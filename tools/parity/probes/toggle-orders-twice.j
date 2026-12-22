//===========================================================================
// PROBE: a toggle's on and off order when it is that way already (#3323). One Paladin after the other gets one ability
// and, 0.2 s apart, the orders off, on, on, off, off. A row each:
//   NAME STEP ORDER true|false cur=CURRENT iID/CURRENT...   what the native answered, the unit's order after it and
//                                    each issued-order event it raised with the unit's order inside it
// The arrows keep an autocast, Immolation, Mana Shield, Defend and Magic Defense their own state. The unit has 200 mana.
// `python3 tools/oww.py parity tools/parity/probes/toggle-orders-twice.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     string array tt_name
//     integer array tt_code
//     string array tt_on
//     string array tt_off
//     integer tt_n = 0
//     integer tt_at = 0
//     integer tt_step = 0
//     unit tt_unit = null
//     string tt_log = ""
// endglobals
//===========================================================================
function TT_Add takes string name, integer abil, string on, string off returns nothing
    set tt_name[tt_n] = name
    set tt_code[tt_n] = abil
    set tt_on[tt_n] = on
    set tt_off[tt_n] = off
    set tt_n = tt_n + 1
endfunction

function TT_Issued takes nothing returns nothing
    if GetTriggerUnit() == tt_unit then
        set tt_log = tt_log + " i" + I2S(GetIssuedOrderId()) + "/" + I2S(GetUnitCurrentOrder(tt_unit))
    endif
endfunction

function TT_Tick takes nothing returns nothing
    local string order
    local boolean b
    if tt_step == 0 then
        if tt_unit != null then
            call RemoveUnit(tt_unit)
        endif
        if tt_at >= tt_n then
            call Preload("PROBE done S end")
            call PreloadGenEnd("toggle-orders-twice.txt")
            call PauseTimer(GetExpiredTimer())
            return
        endif
        set tt_unit = CreateUnit(Player(0), 'Hpal', -1000.0, 0.0, 0.0)
        call SetUnitAcquireRange(tt_unit, 0.0)
        call SetUnitInvulnerable(tt_unit, true)
        call UnitAddAbility(tt_unit, tt_code[tt_at])
        call SetUnitState(tt_unit, UNIT_STATE_MANA, 200.0)
        set tt_step = 1
        return
    endif
    if tt_step == 2 or tt_step == 3 then
        set order = tt_on[tt_at]
    else
        set order = tt_off[tt_at]
    endif
    set tt_log = ""
    set b = IssueImmediateOrder(tt_unit, order)
    if b then
        set order = order + " true"
    else
        set order = order + " false"
    endif
    call Preload("PROBE " + tt_name[tt_at] + " " + I2S(tt_step) + " " + order + " cur=" + I2S(GetUnitCurrentOrder(tt_unit)) + tt_log)
    set tt_step = tt_step + 1
    if tt_step > 5 then
        set tt_step = 0
        set tt_at = tt_at + 1
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function TT_Issued)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call TT_Add("searing", 'AHfa', "flamingarrows", "unflamingarrows")
    call TT_Add("creepsearing", 'ACsa', "flamingarrows", "unflamingarrows")
    call TT_Add("cold", 'AHca', "coldarrows", "uncoldarrows")
    call TT_Add("creepcold", 'ACcw', "coldarrows", "uncoldarrows")
    call TT_Add("black", 'ANba', "blackarrowon", "blackarrowoff")
    call TT_Add("creepblack", 'ACbk', "blackarrowon", "blackarrowoff")
    call TT_Add("poison", 'AEpa', "poisonarrows", "unpoisonarrows")
    call TT_Add("incinerate", 'ANia', "incineratearrowon", "incineratearrowoff")
    call TT_Add("orb", 'Afak', "flamingattack", "unflamingattack")
    call TT_Add("quill", 'ANak', "flamingattack", "unflamingattack")
    call TT_Add("heal", 'Ahea', "healon", "healoff")
    call TT_Add("immolation", 'AEim', "immolation", "unimmolation")
    call TT_Add("manashield", 'ANms', "manashieldon", "manashieldoff")
    call TT_Add("defend", 'Adef', "defend", "undefend")
    call TT_Add("magicdefense", 'Amdf', "magicdefense", "magicundefense")
    call TimerStart(CreateTimer(), 0.2, true, function TT_Tick)
endfunction
