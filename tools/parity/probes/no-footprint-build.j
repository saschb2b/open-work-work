// PROBE (#3252): what 1.29.2 asks of the ground for a building type without a footprint: a Footman type marked as a
// building ('h000'), built by a Peasant type 200 to the west. Seven places by start 0, 420 apart: open ground, cells that
// SetTerrainPathable closed to building, to walking and to both, a Farm, an enemy Footman that is paused, and a tree.
// "PROBE <case> S ..." rows: what the order answered, then the second and the offset at which the building began.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/no-footprint-build.j
// globals
//     unit array nfb_u
//     string array nfb_name
//     string array nfb_row
//     real array nfb_x
//     real array nfb_y
//     integer nfb_n = 0
//     timer nfb_clock = null
// endglobals

function NFB_Type takes integer id, string name returns nothing
endfunction

function NFB_Types takes nothing returns nothing
    call NFB_Type('h000', "hfoo.ubdg=1;ubld=4;ureq=")
    call NFB_Type('h001', "hpea.ubui=h000")
endfunction

function NFB_Began takes nothing returns nothing
    local unit u = GetConstructingStructure()
    local integer i = 0
    loop
        exitwhen i >= nfb_n
        if RAbsBJ(GetUnitX(u) - nfb_x[i]) < 200.0 and RAbsBJ(GetUnitY(u) - nfb_y[i]) < 200.0 then
            set nfb_row[i] = nfb_row[i] + " begins at " + I2S(R2I(GetUnitX(u) - nfb_x[i])) + "," + I2S(R2I(GetUnitY(u) - nfb_y[i])) + " after " + I2S(R2I(TimerGetElapsed(nfb_clock) + 0.5))
        endif
        set i = i + 1
    endloop
    set u = null
endfunction

function NFB_Close takes real x, real y, pathingtype what returns nothing
    local integer i = -2
    local integer j
    loop
        exitwhen i > 2
        set j = -2
        loop
            exitwhen j > 2
            call SetTerrainPathable(x + 32.0 * i, y + 32.0 * j, what, false)
            set j = j + 1
        endloop
        set i = i + 1
    endloop
endfunction

function NFB_Case takes string name returns nothing
    set nfb_name[nfb_n] = name
    set nfb_x[nfb_n] = GetStartLocationX(0) - 640.0 + 420.0 * ModuloInteger(nfb_n, 4)
    set nfb_y[nfb_n] = GetStartLocationY(0) - 320.0 - 320.0 * (nfb_n / 4)
    if name == "building" or name == "both" then
        call NFB_Close(nfb_x[nfb_n], nfb_y[nfb_n], PATHING_TYPE_BUILDABILITY)
    endif
    if name == "walking" or name == "both" then
        call NFB_Close(nfb_x[nfb_n], nfb_y[nfb_n], PATHING_TYPE_WALKABILITY)
    endif
    if name == "farm" then
        call CreateUnit(Player(0), 'hhou', nfb_x[nfb_n], nfb_y[nfb_n], 270.0)
    elseif name == "footman" then
        call PauseUnit(CreateUnit(Player(1), 'hfoo', nfb_x[nfb_n], nfb_y[nfb_n], 270.0), true)
    elseif name == "tree" then
        call CreateDestructable('LTlt', nfb_x[nfb_n], nfb_y[nfb_n], 270.0, 1.0, 0)
    endif
    set nfb_u[nfb_n] = CreateUnit(Player(0), 'h001', nfb_x[nfb_n] - 200.0, nfb_y[nfb_n], 0.0)
    set nfb_n = nfb_n + 1
endfunction

function NFB_Order takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= nfb_n
        set nfb_row[i] = "order " + I2S(IntegerTertiaryOp(IssueBuildOrderById(nfb_u[i], 'h000', nfb_x[i], nfb_y[i]), 1, 0))
        set i = i + 1
    endloop
endfunction

function NFB_Rows takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= nfb_n
        call Preload("PROBE " + nfb_name[i] + " S " + nfb_row[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("no-footprint-build.txt")
endfunction

function NFB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function NFB_Clear)
    call DestroyGroup(g)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
    call NFB_Types()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function NFB_Began)
    set nfb_clock = CreateTimer()
    call TimerStart(nfb_clock, 1000.0, false, null)
    call NFB_Case("open")
    call NFB_Case("building")
    call NFB_Case("walking")
    call NFB_Case("both")
    call NFB_Case("farm")
    call NFB_Case("footman")
    call NFB_Case("tree")
    call TimerStart(CreateTimer(), 1.0, false, function NFB_Order)
    call TimerStart(CreateTimer(), 12.0, false, function NFB_Rows)
endfunction
