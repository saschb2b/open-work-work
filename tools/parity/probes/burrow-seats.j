// PROBE (issue #3311): when an Orc Burrow may attack, by the seats its Peons take. In the map an Orc Peon (opeo) takes
// two of the four seats and a Human Peasant (hpea) one. The Burrow (o000) is a copy with the Zeppelin's Load for Battle
// Stations, which lets one type aboard only. docs/games/warcraft-3/orc-burrows.md says how to make it. A paused Footman
// stands 400 away. Every line has t, the hundredths of a second since he was put there, then
//   in and who is aboard, before that
//   shot at each hit, for 7 s without an order and 6 s after an attack order
//   order and what the attack order returned, then the Burrow's order
// Cases, those that board in their order (2 is a Peon, 1 a Peasant), and what the script removes afterwards:
//   2    22    1    11    1111    12    21    112    12-1 (the first is removed)    12-2    21-1    21-2
//   1-1+1 (the first is removed and a Peasant boards)    2-1+1    1-1+2    21-1+1
// Run: tools/oww.py parity burrow-seats --stock build/holds/g.w3m --ensure --timeout 400
//
// globals
//     integer bs_case = -1
//     integer bs_step = 0
//     unit bs_a = null
//     unit bs_foe = null
//     unit array bs_u
//     string array bs_what
//     string array bs_size
//     integer bs_n = 0
//     real bs_x = 0.0
//     real bs_y = 0.0
//     timer bs_clock = null
//     timer bs_wait = null
//     trigger bs_hit = null
// endglobals

function Bs_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(bs_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Bs_Hit takes nothing returns nothing
    call Bs_Log("shot")
    call SetWidgetLife(bs_foe, 400.0)
endfunction

function Bs_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// A unit aboard is in no rect.
function Bs_Clear takes nothing returns nothing
    local group g = CreateGroup()
    loop
        exitwhen bs_n == 0
        set bs_n = bs_n - 1
        call RemoveUnit(bs_u[bs_n])
        set bs_u[bs_n] = null
    endloop
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Bs_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Bs_Aboard takes nothing returns string
    local string s = "in"
    local integer i = 0
    loop
        exitwhen i == bs_n
        if bs_u[i] != null and (IsUnitInTransport(bs_u[i], bs_a) or IsUnitLoaded(bs_u[i])) then
            set s = s + " " + bs_size[i]
        endif
        set i = i + 1
    endloop
    return s
endfunction

function Bs_Make takes integer i returns nothing
    local integer id = 'hpea'
    if bs_size[i] == "2" then
        set id = 'opeo'
    endif
    set bs_u[i] = CreateUnit(Player(0), id, bs_x - 220.0, bs_y - 120.0 + 80.0 * i, 0.0)
endfunction

function Bs_Board takes integer i returns nothing
    if not IssueTargetOrder(bs_u[i], "board", bs_a) then
        call IssueTargetOrder(bs_u[i], "smart", bs_a) // Open Work Work knows no "board" order
    endif
endfunction

function Bs_Scene takes nothing returns nothing
    set bs_a = CreateUnit(Player(0), 'o000', bs_x, bs_y, 0.0)
    loop
        set bs_size[bs_n] = SubString(bs_what[bs_case], bs_n, bs_n + 1)
        exitwhen bs_size[bs_n] != "1" and bs_size[bs_n] != "2"
        call Bs_Make(bs_n)
        set bs_n = bs_n + 1
    endloop
endfunction

function Bs_Foe takes nothing returns nothing
    set bs_foe = CreateUnit(Player(1), 'hfoo', bs_x + 400.0, bs_y, 180.0)
    call PauseUnit(bs_foe, true)
    set bs_hit = CreateTrigger()
    call TriggerRegisterUnitEvent(bs_hit, bs_foe, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(bs_hit, function Bs_Hit)
    call TimerStart(bs_clock, 1000.0, false, null)
endfunction

// Steps: the Burrow, each boards by "board" 1.5 s after the one before it, one is removed, the Footman, the order.
function Bs_Next takes nothing returns nothing
    local real wait = 1.5
    local integer n
    local boolean cut = false
    if bs_case >= 0 and SubString(bs_what[bs_case], bs_n, bs_n + 1) == "-" then
        set cut = true
    endif
    if bs_case >= 0 and bs_step < bs_n then
        call Bs_Board(bs_step)
    elseif bs_case >= 0 and bs_step == bs_n then
        call Bs_Log(Bs_Aboard())
        if cut then
            set n = S2I(SubString(bs_what[bs_case], bs_n + 1, bs_n + 2)) - 1
            call RemoveUnit(bs_u[n])
            set bs_u[n] = null
            if SubString(bs_what[bs_case], bs_n + 2, bs_n + 3) == "+" then
                set bs_size[n] = SubString(bs_what[bs_case], bs_n + 3, bs_n + 4)
                call Bs_Make(n)
                call Bs_Board(n)
            endif
        endif
    elseif bs_case >= 0 and bs_step == bs_n + 1 then
        call Bs_Log(Bs_Aboard())
        call Bs_Foe()
        set wait = 7.0
    elseif bs_case >= 0 and bs_step == bs_n + 2 then
        if IssueTargetOrder(bs_a, "attack", bs_foe) then
            call Bs_Log("order true " + I2S(GetUnitCurrentOrder(bs_a)))
        else
            call Bs_Log("order false " + I2S(GetUnitCurrentOrder(bs_a)))
        endif
        set wait = 6.0
    else
        if bs_hit != null then
            call DestroyTrigger(bs_hit)
            set bs_hit = null
        endif
        call Bs_Clear()
        set bs_case = bs_case + 1
        set bs_step = -1
        if bs_what[bs_case] == null then
            call Preload("PROBE done S end")
            call PreloadGenEnd("burrowseats.txt")
            return
        endif
        call Preload("PROBE case " + bs_what[bs_case])
        call TimerStart(bs_clock, 1000.0, false, null)
        call Bs_Scene()
        set wait = 0.5
    endif
    set bs_step = bs_step + 1
    call TimerStart(bs_wait, wait, false, function Bs_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set bs_what[0] = "2"
    set bs_what[1] = "22"
    set bs_what[2] = "1"
    set bs_what[3] = "11"
    set bs_what[4] = "1111"
    set bs_what[5] = "12"
    set bs_what[6] = "21"
    set bs_what[7] = "112"
    set bs_what[8] = "12-1"
    set bs_what[9] = "12-2"
    set bs_what[10] = "21-1"
    set bs_what[11] = "21-2"
    set bs_what[12] = "1-1+1"
    set bs_what[13] = "2-1+1"
    set bs_what[14] = "1-1+2"
    set bs_what[15] = "21-1+1"
    set bs_clock = CreateTimer()
    set bs_wait = CreateTimer()
    set bs_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set bs_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call Bs_Next()
endfunction
