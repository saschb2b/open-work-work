// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3222): the clips of Stone Form.
//   s1  the northern row lands, west to east, each Gargoyle 0.35 s after its neighbour
//   s2  that row leaves the stone, each 0.12 s after its neighbour
//   s3  the southern row: 0 leaves the stone and walks 0.2 s later, 1 lands and is ordered back 1.3 s later, 2 lands and
//       is told to walk 0.3 s later, 3 leaves the stone and lands again 1.5 s later, 4 is created as a statue and leaves
//       the stone, 5 lands and dies 1.5 s later
// Rows: each change of a unit's type, height (rounded to 10) and order, with the seconds since its stage; what each
// order returned.
// globals
//     unit array sf_unit
//     string array sf_was
//     integer sf_next = 0
//     integer sf_tick = 0
//     string sf_order = ""
//     integer sf_count = 0
// endglobals

function SF_Unit takes integer i, integer id, real x, real y returns nothing
    set sf_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitAcquireRange(sf_unit[i], 0.0)
endfunction

function SF_Order takes integer i, string order returns nothing
    local boolean ok = IssueImmediateOrder(sf_unit[i], order)
    if ok then
        call IP_Row("T" + I2S(sf_tick * 5) + " " + I2S(i) + " " + order + " taken")
    else
        call IP_Row("T" + I2S(sf_tick * 5) + " " + I2S(i) + " " + order + " refused")
    endif
endfunction

function SF_Walk takes integer i returns nothing
    if IssuePointOrder(sf_unit[i], "move", GetUnitX(sf_unit[i]), GetUnitY(sf_unit[i]) - 200.0) then
        call IP_Row("T" + I2S(sf_tick * 5) + " " + I2S(i) + " move taken")
    else
        call IP_Row("T" + I2S(sf_tick * 5) + " " + I2S(i) + " move refused")
    endif
endfunction

function SF_Watch takes nothing returns nothing
    local integer i = 0
    local string s
    set sf_tick = sf_tick + 1
    loop
        exitwhen i > 13
        if sf_unit[i] != null then
            set s = UnitId2String(GetUnitTypeId(sf_unit[i])) + " h=" + I2S(R2I(GetUnitFlyHeight(sf_unit[i]) / 10.0 + 0.5) * 10) + " ord=" + I2S(GetUnitCurrentOrder(sf_unit[i]))
            if s != sf_was[i] then
                set sf_was[i] = s
                if i == 0 or i == 7 or i > 7 then
                    call IP_Row("T" + I2S(sf_tick * 5) + " " + I2S(i) + " " + s)
                endif
            endif
        endif
        set i = i + 1
    endloop
    if ip_stage == 3 then
        if sf_tick == 4 then
            call SF_Walk(8)
        elseif sf_tick == 6 then
            call SF_Walk(10)
        elseif sf_tick == 26 then
            call SF_Order(9, "unstoneform")
        elseif sf_tick == 30 then
            call SF_Order(11, "stoneform")
            call KillUnit(sf_unit[13])
        endif
    endif
endfunction

function SF_Next takes nothing returns nothing
    call SF_Order(sf_next, sf_order)
    set sf_next = sf_next + 1
    if sf_next > 7 then
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    set sf_tick = 0
    set sf_next = 0
    if ip_stage == 1 then
        set sf_order = "stoneform"
        call TimerStart(CreateTimer(), 0.35, true, function SF_Next)
    elseif ip_stage == 2 then
        set sf_order = "unstoneform"
        call TimerStart(CreateTimer(), 0.12, true, function SF_Next)
    elseif ip_stage == 3 then
        call SF_Order(8, "unstoneform")
        call SF_Order(9, "stoneform")
        call SF_Order(10, "stoneform")
        call SF_Order(11, "unstoneform")
        call SF_Order(12, "unstoneform")
        call SF_Order(13, "stoneform")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    call IP_Clean()
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    loop
        exitwhen i > 7
        call SF_Unit(i, 'ugar', -770.0 + 220.0 * I2R(i), 150.0)
        set i = i + 1
    endloop
    loop
        exitwhen i > 13
        if i == 8 or i == 11 or i == 12 then
            call SF_Unit(i, 'ugrm', -770.0 + 300.0 * I2R(i - 8), -300.0)
        else
            call SF_Unit(i, 'ugar', -770.0 + 300.0 * I2R(i - 8), -300.0)
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.05, true, function SF_Watch)
    call IP_Begin(60.0)
endfunction
