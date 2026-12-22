// PROBE (issue #3293): does a unit made with its default autocast switched on issue that autocast's on order while the
// spell's research is missing? Units of player 0 made one by one, first without the research and then with it: a Crypt
// Fiend (Web, Ruwb), a Shaman (Bloodlust, Rost level 2), a Dryad (Abolish Magic, Resi) and, to compare, a Priest (Heal,
// no research). Each time the Crypt Fiend then burrows and rises.
// A line per issued order: the unit's type, the order and the order the unit reads as its current one.
// Run: tools/oww.py parity autocast-pending-order --ensure --timeout 120
//
// globals
//     timer apo_wait = null
//     unit apo_u = null
//     integer apo_step = 0
//     string apo_made = ""
// endglobals

function Apo_Name takes unit u returns string
    local integer id = GetUnitTypeId(u)
    if id == 'ucry' then
        return "fiend"
    elseif id == 'ucrm' then
        return "burrowed"
    elseif id == 'oshm' then
        return "shaman"
    elseif id == 'edry' then
        return "dryad"
    elseif id == 'hmpr' then
        return "priest"
    endif
    return "other"
endfunction

function Apo_Event takes nothing returns nothing
    local unit u = GetTriggerUnit()
    call Preload("PROBE " + apo_made + " " + Apo_Name(u) + " order " + I2S(GetIssuedOrderId()) + " now " + I2S(GetUnitCurrentOrder(u)))
    set u = null
endfunction

function Apo_Make takes integer id returns nothing
    local unit u = CreateUnit(Player(0), id, GetStartLocationX(0), GetStartLocationY(0), 270.0)
    call Preload("PROBE " + apo_made + " " + Apo_Name(u) + " made now " + I2S(GetUnitCurrentOrder(u)))
    if id == 'ucry' then
        set apo_u = u
    endif
    set u = null
endfunction

function Apo_MakeAll takes string s returns nothing
    set apo_made = s
    call Apo_Make('hmpr')
    call Apo_Make('oshm')
    call Apo_Make('edry')
    call Apo_Make('ucry')
endfunction

function Apo_Next takes nothing returns nothing
    set apo_step = apo_step + 1
    if apo_step == 1 or apo_step == 5 then
        if apo_step == 5 then
            call SetPlayerTechResearched(Player(0), 'Ruwb', 1)
            call SetPlayerTechResearched(Player(0), 'Rost', 2)
            call SetPlayerTechResearched(Player(0), 'Resi', 1)
            call Apo_MakeAll("researched")
        else
            call Apo_MakeAll("pending")
        endif
    elseif apo_step == 2 or apo_step == 6 then
        call IssueImmediateOrder(apo_u, "burrow")
    elseif apo_step == 3 or apo_step == 7 then
        call IssueImmediateOrder(apo_u, "unburrow")
    elseif apo_step == 9 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("autocastpendingorder.txt")
        return
    endif
    call TimerStart(apo_wait, 2.5, false, function Apo_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set apo_wait = CreateTimer()
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Apo_Event)
    call TimerStart(apo_wait, 1.0, false, function Apo_Next)
    set t = null
endfunction
