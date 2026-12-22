// PROBE (issue #3324): what a unit's autocast is after it changed its form, and when the change or a late research issues
// the autocast's on order. One unit after the other, ordered around its forms. A step takes 2.5 s, a letter each:
//   u ravenform, d unravenform, n faeriefireon, f faeriefireoff      b burrow, r unburrow, w webon, x weboff
//   k gives the unit's player Reec (Faerie Fire of the crow), j Ruwb (Web), o Rost 2 (Bloodlust), i Resi (Abolish Magic)
//   e puts a paused enemy Footman beside the unit; "marked" is whether it has Faerie Fire at the end
// An on order is refused where the autocast is on already, an off order where it is off: "refused f" at a case's end
// says that Faerie Fire was off.
// Cases without the crow's and the Crypt Fiend's research, then the same with both ("known-"). In a "late-" case the
// unit belongs to a player of its own, who gets the research while the unit lives.
// A line per issued order: step, the unit's type, the order, the one the unit reads as current and the seconds since the
// step began.
// Run: tools/oww.py parity crow-landing-autocast --ensure --timeout 700
//
// globals
//     timer cla_wait = null
//     timer cla_clock = null
//     unit cla_u = null
//     unit cla_foe = null
//     integer cla_case = 0
//     integer cla_step = 0
//     string cla_name = ""
//     string array cla_names
//     integer array cla_ids
//     string array cla_orders
//     integer array cla_owner
//     integer cla_n = 0
//     integer cla_late = 1
// endglobals

function Cla_Type takes unit u returns string
    local integer id = GetUnitTypeId(u)
    if id == 'edot' then
        return "druid"
    elseif id == 'edtm' then
        return "crow"
    elseif id == 'ucry' then
        return "fiend"
    elseif id == 'ucrm' then
        return "burrowed"
    endif
    return "other"
endfunction

function Cla_Event takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer t = R2I(TimerGetElapsed(cla_clock) * 10.0 + 0.5)
    call Preload("PROBE " + cla_name + " " + I2S(cla_step) + " " + Cla_Type(u) + " order " + OrderId2String(GetIssuedOrderId()) + " now " + OrderId2String(GetUnitCurrentOrder(u)) + " at " + I2S(t / 10) + "." + I2S(t - t / 10 * 10))
    set u = null
endfunction

function Cla_Add takes string name, integer id, string orders returns nothing
    set cla_n = cla_n + 1
    set cla_names[cla_n] = name
    set cla_ids[cla_n] = id
    set cla_orders[cla_n] = orders
    set cla_owner[cla_n] = 0
    if SubString(name, 0, 5) == "late-" then
        set cla_late = cla_late + 1
        set cla_owner[cla_n] = cla_late
    endif
endfunction

function Cla_Order takes string s returns nothing
    if not IssueImmediateOrder(cla_u, s) then
        call Preload("PROBE " + cla_name + " " + I2S(cla_step) + " refused " + s)
    endif
endfunction

function Cla_Do takes string s returns nothing
    if s == "u" then
        call Cla_Order("ravenform")
    elseif s == "d" then
        call Cla_Order("unravenform")
    elseif s == "n" then
        call Cla_Order("faeriefireon")
    elseif s == "f" then
        call Cla_Order("faeriefireoff")
    elseif s == "b" then
        call Cla_Order("burrow")
    elseif s == "r" then
        call Cla_Order("unburrow")
    elseif s == "w" then
        call Cla_Order("webon")
    elseif s == "x" then
        call Cla_Order("weboff")
    elseif s == "k" then
        call SetPlayerTechResearched(GetOwningPlayer(cla_u), 'Reec', 1)
    elseif s == "j" then
        call SetPlayerTechResearched(GetOwningPlayer(cla_u), 'Ruwb', 1)
    elseif s == "o" then
        call SetPlayerTechResearched(GetOwningPlayer(cla_u), 'Rost', 2)
    elseif s == "i" then
        call SetPlayerTechResearched(GetOwningPlayer(cla_u), 'Resi', 1)
    elseif s == "e" then
        set cla_foe = CreateUnit(Player(1), 'hfoo', GetUnitX(cla_u) + 300.0, GetUnitY(cla_u), 180.0)
        call PauseUnit(cla_foe, true)
    endif
endfunction

function Cla_Next takes nothing returns nothing
    set cla_step = cla_step + 1
    call TimerStart(cla_clock, 100.0, false, null)
    if cla_u != null then
        if cla_step <= StringLength(cla_orders[cla_case]) then
            call Cla_Do(SubString(cla_orders[cla_case], cla_step - 1, cla_step))
            call TimerStart(cla_wait, 2.5, false, function Cla_Next)
            return
        endif
        if cla_foe != null then
            if GetUnitAbilityLevel(cla_foe, 'Bfae') > 0 then
                call Preload("PROBE " + cla_name + " marked")
            else
                call Preload("PROBE " + cla_name + " not marked")
            endif
            call RemoveUnit(cla_foe)
            set cla_foe = null
        endif
        call Preload("PROBE " + cla_name + " ends as " + Cla_Type(cla_u))
        call RemoveUnit(cla_u)
        set cla_u = null
    endif
    set cla_case = cla_case + 1
    if cla_case > cla_n then
        call Preload("PROBE done S end")
        call PreloadGenEnd("crowlandingautocast.txt")
        return
    endif
    set cla_name = cla_names[cla_case]
    set cla_step = 0
    if SubString(cla_name, 0, 6) == "known-" then
        call SetPlayerTechResearched(Player(0), 'Reec', 1)
        call SetPlayerTechResearched(Player(0), 'Ruwb', 1)
    endif
    set cla_u = CreateUnit(Player(cla_owner[cla_case]), cla_ids[cla_case], GetStartLocationX(0), GetStartLocationY(0), 270.0)
    call SetUnitState(cla_u, UNIT_STATE_MANA, 400.0)
    call TimerStart(cla_wait, 1.0, false, function Cla_Next)
endfunction

function Cla_Set takes string s returns nothing
    call Cla_Add(s + "druid", 'edot', "ududf")
    call Cla_Add(s + "druid-off", 'edot', "fudf")
    call Cla_Add(s + "druid-air", 'edot', "ufduf")
    call Cla_Add(s + "crow", 'edtm', "dudf")
    call Cla_Add(s + "crow-off", 'edtm', "fduf")
    call Cla_Add(s + "crow-set", 'edtm', "dnudf")
    call Cla_Add(s + "fiend", 'ucry', "brx")
    call Cla_Add(s + "fiend-off", 'ucry', "xbrx")
    call Cla_Add(s + "burrowed", 'ucrm', "rbrx")
    call Cla_Add(s + "burrowed-set", 'ucrm', "rwbrx")
endfunction

function Cla_Player takes trigger t, player p returns nothing
    call SetPlayerTechResearched(p, 'Redt', 2)
    call SetPlayerTechResearched(p, 'Rubu', 1)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 2
    call PreloadGenClear()
    call PreloadGenStart()
    set cla_wait = CreateTimer()
    set cla_clock = CreateTimer()
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call Cla_Set("")
    call Cla_Add("foe-druid", 'edot', "ude..")
    call Cla_Add("foe-crow", 'edtm', "de..")
    call Cla_Add("late-crow", 'edtm', "kdud")
    call Cla_Add("late-air", 'edot', "ukd")
    call Cla_Add("late-land", 'edtm', "dkud")
    call Cla_Add("late-fiend", 'ucry', "jbr")
    call Cla_Add("late-dug", 'ucry', "bjr")
    call Cla_Add("late-risen", 'ucrm', "rjx")
    call Cla_Add("late-shaman", 'oshm', "o")
    call Cla_Add("late-dryad", 'edry', "i")
    call Cla_Set("known-")
    call Cla_Player(t, Player(0))
    loop
        exitwhen i > cla_late
        call Cla_Player(t, Player(i))
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Cla_Event)
    call TimerStart(cla_wait, 1.0, false, function Cla_Next)
    set t = null
endfunction
