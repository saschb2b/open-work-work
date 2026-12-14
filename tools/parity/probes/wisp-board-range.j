//===========================================================================
// PROBE (issue #1680): from where a unit ordered into a structure that holds it boards: a Wisp ordered to harvest an
// Entangled Gold Mine (Aenc, range 120, mine collision 50, 16x16Goldmine.tga) and a Peon right-clicking an Orc Burrow
// (Abun, range 120, Burrow collision 72, 6x6SimpleSolid.tga). Lost Temple: Player 3 gets MeleeStartingUnitsNightElf and
// loses its Wisps (the Tree of Life stays: without it the harvest order does nothing); Player 1 gets a Burrow at its
// start location. Then, one at a time, a worker is made at offset (ox, oy) from the structure's centre, facing it,
// and ordered in. Every 0.05 s until it is hidden (or 3 s pass) its place is sampled. Row "b <k> <ox> <oy> <t> <x> <y>":
// k w (Wisp) or p (Peon), t the seconds from the order until it was hidden, x y its offset from the structure's centre
// at the last sample before it was, then its offset where it was hidden. "n <k> <ox> <oy> <x> <y>" when it was not hidden in 3 s. Each worker is removed
// after. "m" and "u" are the mine's and the Burrow's places, "h" the Tree of Life's offset from the mine.
// Run: tools/oww.py parity tools/parity/probes/wisp-board-range.j --record
//
// globals
//         unit array wbr_host
//         unit wbr_wisp = null
//         integer wbr_scene = 0
//         integer wbr_count = 0
//         integer wbr_ticks = 0
//         real wbr_x = 0.0
//         real wbr_y = 0.0
//         integer array wbr_kind
//         real array wbr_ox
//         real array wbr_oy
// endglobals
//===========================================================================
function Wbr_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Wbr_Next takes nothing returns nothing
    local real ox
    local real oy
    local unit h
    if wbr_scene >= wbr_count then
        call PauseTimer(GetExpiredTimer())
        call Wbr_Log("done S end")
        call PreloadGenEnd("wispboard1680.txt")
        return
    endif
    set ox = wbr_ox[wbr_scene]
    set oy = wbr_oy[wbr_scene]
    set h = wbr_host[wbr_kind[wbr_scene]]
    if wbr_kind[wbr_scene] == 0 then
        set wbr_wisp = CreateUnit(Player(3), 'ewsp', GetUnitX(h) + ox, GetUnitY(h) + oy, Atan2(-oy, -ox) * bj_RADTODEG)
    else
        set wbr_wisp = CreateUnit(Player(1), 'opeo', GetUnitX(h) + ox, GetUnitY(h) + oy, Atan2(-oy, -ox) * bj_RADTODEG)
    endif
    set wbr_x = GetUnitX(wbr_wisp) - GetUnitX(h)
    set wbr_y = GetUnitY(wbr_wisp) - GetUnitY(h)
    set wbr_ticks = 0
    if wbr_kind[wbr_scene] == 0 then
        call IssueTargetOrder(wbr_wisp, "harvest", h)
    else
        call IssueTargetOrder(wbr_wisp, "smart", h)
    endif
    set h = null
endfunction

function Wbr_Tick takes nothing returns nothing
    local string head
    local unit h
    if wbr_wisp == null then
        call Wbr_Next()
        return
    endif
    set h = wbr_host[wbr_kind[wbr_scene]]
    set head = SubString("wp", wbr_kind[wbr_scene], wbr_kind[wbr_scene] + 1) + " " + I2S(R2I(wbr_ox[wbr_scene])) + " " + I2S(R2I(wbr_oy[wbr_scene]))
    if IsUnitHidden(wbr_wisp) then
        call Wbr_Log("b " + head + " " + R2SW(wbr_ticks * 0.05, 1, 2) + " " + I2S(R2I(wbr_x)) + " " + I2S(R2I(wbr_y)) + " " + I2S(R2I(GetUnitX(wbr_wisp) - GetUnitX(h))) + " " + I2S(R2I(GetUnitY(wbr_wisp) - GetUnitY(h))))
    elseif wbr_ticks >= 60 then
        call Wbr_Log("n " + head + " " + I2S(R2I(GetUnitX(wbr_wisp) - GetUnitX(h))) + " " + I2S(R2I(GetUnitY(wbr_wisp) - GetUnitY(h))))
    else
        set wbr_x = GetUnitX(wbr_wisp) - GetUnitX(h)
        set wbr_y = GetUnitY(wbr_wisp) - GetUnitY(h)
        set wbr_ticks = wbr_ticks + 1
        set h = null
        return
    endif
    call RemoveUnit(wbr_wisp)
    set wbr_wisp = null
    set wbr_scene = wbr_scene + 1
    set h = null
endfunction

function Wbr_Scene takes integer kind, real ox, real oy returns nothing
    set wbr_kind[wbr_count] = kind
    set wbr_ox[wbr_count] = ox
    set wbr_oy[wbr_count] = oy
    set wbr_count = wbr_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call MeleeStartingUnitsNightElf(Player(3), GetStartLocationLoc(3), false, false, false)
    call GroupEnumUnitsOfPlayer(g, Player(3), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'egol' then
            set wbr_host[0] = u
        elseif GetUnitTypeId(u) == 'ewsp' then
            call RemoveUnit(u)
        endif
    endloop
    call GroupEnumUnitsOfPlayer(g, Player(3), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'etol' then
            call Wbr_Log("h " + I2S(R2I(GetUnitX(u) - GetUnitX(wbr_host[0]))) + " " + I2S(R2I(GetUnitY(u) - GetUnitY(wbr_host[0]))))
        endif
    endloop
    call DestroyGroup(g)
    set g = null
    set wbr_host[1] = CreateUnit(Player(1), 'otrb', GetStartLocationX(1), GetStartLocationY(1), 270.0)
    call Wbr_Log("m " + I2S(R2I(GetUnitX(wbr_host[0]))) + " " + I2S(R2I(GetUnitY(wbr_host[0]))))
    call Wbr_Log("u " + I2S(R2I(GetUnitX(wbr_host[1]))) + " " + I2S(R2I(GetUnitY(wbr_host[1]))))
    // Wisp: south and east, as first measured
    call Wbr_Scene(0, 0.0, -170.0)
    call Wbr_Scene(0, 0.0, -220.0)
    call Wbr_Scene(0, 0.0, -300.0)
    call Wbr_Scene(0, 205.0, 0.0)
    call Wbr_Scene(0, 250.0, 0.0)
    call Wbr_Scene(0, 300.0, 0.0)
    // north and west
    call Wbr_Scene(0, 0.0, 170.0)
    call Wbr_Scene(0, 0.0, 220.0)
    call Wbr_Scene(0, 0.0, 300.0)
    call Wbr_Scene(0, -205.0, 0.0)
    call Wbr_Scene(0, -250.0, 0.0)
    call Wbr_Scene(0, -300.0, 0.0)
    // off the axes: along a side, and toward a corner
    call Wbr_Scene(0, 120.0, -300.0)
    call Wbr_Scene(0, -120.0, -300.0)
    call Wbr_Scene(0, 300.0, 120.0)
    call Wbr_Scene(0, 300.0, -120.0)
    call Wbr_Scene(0, 260.0, -260.0)
    call Wbr_Scene(0, -260.0, 260.0)
    call Wbr_Scene(0, 260.0, 260.0)
    call Wbr_Scene(0, -260.0, -260.0)
    // Peon into a Burrow: the four sides and two corners
    call Wbr_Scene(1, 300.0, 0.0)
    call Wbr_Scene(1, -300.0, 0.0)
    call Wbr_Scene(1, 0.0, 300.0)
    call Wbr_Scene(1, 0.0, -300.0)
    call Wbr_Scene(1, 260.0, 260.0)
    call Wbr_Scene(1, -260.0, -260.0)
    call TimerStart(CreateTimer(), 0.05, true, function Wbr_Tick)
endfunction
