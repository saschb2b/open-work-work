// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3077): a Phoenix turns into its egg and hatches.
//   s1  the row of seven Phoenixes is killed, west to east, each 0.35 s after its neighbour; ten seconds later they
//       hatch the same way
// South of the row from the west: a Phoenix nobody touches, an egg a script made, and a Footman given Aphx, killed as s1
// begins.
// Rows: each change of the first Phoenix's and the Footman's type, height (rounded to 10) and order, with the seconds
// since the stage.
// globals
//     unit array pe_unit
//     string array pe_was
//     integer pe_next = 0
//     integer pe_tick = 0
//     integer pe_count = 10
// endglobals

function PE_Unit takes integer i, integer id, real x, real y returns nothing
    set pe_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitAcquireRange(pe_unit[i], 0.0)
endfunction

function PE_Watch takes nothing returns nothing
    local integer i = 0
    local string s
    set pe_tick = pe_tick + 1
    loop
        exitwhen i == pe_count
        if i == 0 or i > 6 then
            set s = UnitId2String(GetUnitTypeId(pe_unit[i])) + " h=" + I2S(R2I(GetUnitFlyHeight(pe_unit[i]) / 10.0 + 0.5) * 10) + " ord=" + I2S(GetUnitCurrentOrder(pe_unit[i]))
            if s != pe_was[i] then
                set pe_was[i] = s
                call IP_Row("T" + I2S(pe_tick * 5) + " " + I2S(i) + " " + s)
            endif
        endif
        set i = i + 1
    endloop
endfunction

function PE_Next takes nothing returns nothing
    call KillUnit(pe_unit[pe_next])
    set pe_next = pe_next + 1
    if pe_next > 6 then
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    set pe_tick = 0
    set pe_next = 0
    if ip_stage == 1 then
        call KillUnit(pe_unit[9])
        call TimerStart(CreateTimer(), 0.35, true, function PE_Next)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    call IP_Clean()
    loop
        exitwhen i > 6
        call PE_Unit(i, 'hphx', -750.0 + 250.0 * I2R(i), 200.0)
        set i = i + 1
    endloop
    call PE_Unit(7, 'hphx', -500.0, -350.0)
    call PE_Unit(8, 'hpxe', 0.0, -350.0)
    call PE_Unit(9, 'hfoo', 400.0, -350.0)
    call UnitAddAbility(pe_unit[9], 'Aphx')
    call TimerStart(CreateTimer(), 0.05, true, function PE_Watch)
    call IP_Begin(40.0)
endfunction
