// PROBE (issue #3296): a unit whose default autocast waits for its research issues the autocast's on order when the
// research comes. When, against EVENT_PLAYER_UNIT_RESEARCH_FINISH, and under which current order? All units are Player
// 0's and made without the research:
//   fiend-idle, fiend-walks (patrols), fiend-dug (burrows first, rises 36 s in), fiend-back (burrowed and risen before)
//     and a Crypt that researches Web (Ruwb, 30 s)
//   crow-idle, crow-walks, crow-landed (made as a crow, landed before the research, takes off after it), crow-back (a
//     druid that took off and landed, takes off again after it) and an Ancient of Wind that researches Reec (20 s)
//   shaman-idle, shaman-walks: a script gives Rost 1 at 40 s and Rost 2 at 41 s
// A line per order without a target: the unit, the order and the one it reads as current. The walking ones also tell
// their order and whether they move, at 7, 27, 39 and 43 s. At 44 s each unit gets its autocast's off order; "was off"
// is a refusal.
// Run: tools/oww.py parity autocast-at-research --ensure --timeout 200
//
// globals
//     timer aar_wait = null
//     integer aar_n = 0
//     integer aar_step = 0
//     unit array aar_u
//     string array aar_names
//     string array aar_off
//     real array aar_x
//     real array aar_y
//     boolean array aar_moved
//     unit aar_crypt = null
//     unit aar_wind = null
// endglobals

function Aar_Name takes unit u returns string
    local integer i = 1
    loop
        exitwhen i > aar_n
        if aar_u[i] == u then
            return aar_names[i]
        endif
        set i = i + 1
    endloop
    return ""
endfunction

function Aar_Event takes nothing returns nothing
    local string s = Aar_Name(GetTriggerUnit())
    if s != "" and aar_step < 44 then
        call Preload("PROBE " + s + " order " + OrderId2String(GetIssuedOrderId()) + " now " + OrderId2String(GetUnitCurrentOrder(GetTriggerUnit())))
    endif
endfunction

function Aar_Finish takes nothing returns nothing
    if GetResearched() == 'Ruwb' then
        call Preload("PROBE all finish Ruwb")
    elseif GetResearched() == 'Reec' then
        call Preload("PROBE all finish Reec")
    endif
endfunction

function Aar_Add takes string name, integer id, string off, boolean walks returns nothing
    local real x = GetStartLocationX(0) - 700.0 + 200.0 * aar_n
    local real y = GetStartLocationY(0) - 500.0
    set aar_n = aar_n + 1
    set aar_names[aar_n] = name
    set aar_off[aar_n] = off
    set aar_u[aar_n] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitState(aar_u[aar_n], UNIT_STATE_MANA, 400.0)
    if walks then
        call IssuePointOrder(aar_u[aar_n], "patrol", x, y - 500.0)
    endif
endfunction

function Aar_Do takes integer i, string order returns nothing
    if not IssueImmediateOrder(aar_u[i], order) then
        call Preload("PROBE " + aar_names[i] + " refused " + order)
    endif
endfunction

function Aar_Research takes unit u, integer id returns nothing
    if not IssueImmediateOrderById(u, id) then
        call Preload("PROBE all research refused")
    endif
endfunction

// What a walking unit does: its order and whether it moved in one of the last two seconds. One second is not enough: a
// unit that turns round in the middle of it is back where it was.
function Aar_Look takes integer i returns nothing
    local real dx = GetUnitX(aar_u[i]) - aar_x[i]
    local real dy = GetUnitY(aar_u[i]) - aar_y[i]
    local boolean moved = dx * dx + dy * dy > 100.0
    local string s = " stands under "
    if moved or aar_moved[i] then
        set s = " moves under "
    endif
    set aar_moved[i] = moved
    set aar_x[i] = GetUnitX(aar_u[i])
    set aar_y[i] = GetUnitY(aar_u[i])
    if aar_step == 7 or aar_step == 27 or aar_step == 39 or aar_step == 43 then
        call Preload("PROBE " + aar_names[i] + s + OrderId2String(GetUnitCurrentOrder(aar_u[i])))
    endif
endfunction

function Aar_Second takes nothing returns nothing
    local integer i = 1
    set aar_step = aar_step + 1
    if aar_n >= 10 then
        call Aar_Look(2)
        call Aar_Look(6)
        call Aar_Look(10)
    endif
    if aar_step == 1 then
        call Aar_Add("fiend-idle", 'ucry', "weboff", false)
        call Aar_Add("fiend-walks", 'ucry', "weboff", true)
        call Aar_Add("fiend-dug", 'ucry', "weboff", false)
        call Aar_Add("fiend-back", 'ucry', "weboff", false)
        call Aar_Add("crow-idle", 'edtm', "faeriefireoff", false)
        call Aar_Add("crow-walks", 'edtm', "faeriefireoff", true)
        call Aar_Add("crow-landed", 'edtm', "faeriefireoff", false)
        call Aar_Add("crow-back", 'edot', "faeriefireoff", false)
        call Aar_Add("shaman-idle", 'oshm', "bloodlustoff", false)
        call Aar_Add("shaman-walks", 'oshm', "bloodlustoff", true)
    elseif aar_step == 2 then
        call Aar_Do(3, "burrow")
        call Aar_Do(4, "burrow")
        call Aar_Do(7, "unravenform")
        call Aar_Do(8, "ravenform")
    elseif aar_step == 5 then
        call Aar_Do(4, "unburrow")
        call Aar_Do(8, "unravenform")
    elseif aar_step == 8 then
        call Aar_Research(aar_crypt, 'Ruwb')
        call Aar_Research(aar_wind, 'Reec')
    elseif aar_step == 32 then
        call Aar_Do(7, "ravenform")
        call Aar_Do(8, "ravenform")
    elseif aar_step == 40 then
        call Aar_Do(3, "unburrow")
        call SetPlayerTechResearched(Player(0), 'Rost', 1)
    elseif aar_step == 41 then
        call Preload("PROBE all script Rost 2")
        call SetPlayerTechResearched(Player(0), 'Rost', 2)
        call Preload("PROBE all script done")
    elseif aar_step == 44 then
        loop
            exitwhen i > aar_n
            if IssueImmediateOrder(aar_u[i], aar_off[i]) then
                call Preload("PROBE " + aar_names[i] + " was on")
            else
                call Preload("PROBE " + aar_names[i] + " was off")
            endif
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("autocastatresearch.txt")
        call PauseTimer(aar_wait)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0) + 300.0
    call PreloadGenClear()
    call PreloadGenStart()
    set aar_wait = CreateTimer()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call CreateUnit(Player(0), 'unp2', x - 700.0, y + 200.0, 270.0)
    call CreateUnit(Player(0), 'ugrv', x - 200.0, y + 200.0, 270.0)
    call CreateUnit(Player(0), 'etoe', x + 700.0, y + 200.0, 270.0)
    set aar_crypt = CreateUnit(Player(0), 'usep', x + 200.0, y + 200.0, 270.0)
    set aar_wind = CreateUnit(Player(0), 'eaow', x, y + 700.0, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Aar_Event)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_RESEARCH_FINISH, null)
    call TriggerAddAction(t, function Aar_Finish)
    call TimerStart(aar_wait, 1.0, true, function Aar_Second)
    set t = null
endfunction
