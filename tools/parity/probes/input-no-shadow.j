// SCENE for input-probe.py on the map of no-shadow.py (#3049): which unit types have no shadow. From straight above;
// every unit has vertex alpha 0, which leaves its shadow whole. West to east, then the southern row.
//   s1, s2  the stock types whose data has no shadow (_)
//   s3  two more of them, then a Footman, an Archmage and a Gryphon Rider to compare with
//   s4  Footmen with an edited shadow: empty, _, a name that is no file, Shadow.blp, width 0, height 0, both 0, ShadowFlyer
//   s5  Houses with an edited shadow: _, empty, no file, _ beside a unit shadow, their own beside a unit shadow
//   s6  two Crypt Fiends, a Forgotten One (a building that names a unit shadow only) and two Ancient Protectors
//   s7  the first Fiend burrowed and the first Ancient uprooted   s8  the other Ancient uproots   s9  it roots again
// globals
//     unit array ns_unit
// endglobals

function NS_Unit takes integer i, integer id returns nothing
    local real x = -480.0 + 320.0 * I2R(ModuloInteger(i, 4))
    local real y = 320.0 - 320.0 * I2R(i / 4)
    set ns_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitPathing(ns_unit[i], false)
    call SetUnitX(ns_unit[i], x)
    call SetUnitY(ns_unit[i], y)
    call SetUnitVertexColor(ns_unit[i], 255, 255, 255, 0)
    call IP_Row("UNIT " + I2S(ip_stage) + " " + I2S(i) + " " + GetUnitName(ns_unit[i]))
    if ip_stage < 6 then
        call PauseUnit(ns_unit[i], true)
    endif
endfunction

function NS_Row takes integer i, integer a, integer b, integer c, integer d returns nothing
    call NS_Unit(i, a)
    call NS_Unit(i + 1, b)
    if c != 0 then
        call NS_Unit(i + 2, c)
    endif
    if d != 0 then
        call NS_Unit(i + 3, d)
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    call ClearSelection()
    loop
        exitwhen i > 7 or n >= 7 // s7 and on go on with the units of s6
        if ns_unit[i] != null then
            call RemoveUnit(ns_unit[i])
            set ns_unit[i] = null
        endif
        set i = i + 1
    endloop
    if n == 1 then
        call NS_Row(0, 'ewsp', 'ucrm', 'ucsB', 'ucsC')
        call NS_Row(4, 'uplg', 'nbnb', 'nmys', 'nnrs')
    elseif n == 2 then
        call NS_Row(0, 'nsbs', 'ntor', 'ncop', 'ncp2')
        call NS_Row(4, 'ncp3', 'Nkjx', 'Hgam', 'hprt')
    elseif n == 3 then
        call NS_Row(0, 'nzin', 'nzlc', 'hfoo', 'Hamg')
        call NS_Row(4, 'hgry', 'hgry', 0, 0)
    elseif n == 4 then
        call NS_Row(0, 'h000', 'h001', 'h002', 'h003')
        call NS_Row(4, 'h004', 'h005', 'h006', 'h007')
    elseif n == 5 then
        call NS_Row(0, 'h008', 'h009', 'h00A', 'h00B')
        call NS_Row(4, 'h00C', 'hhou', 0, 0)
    elseif n == 6 then
        call NS_Row(0, 'ucry', 'ucry', 'nfgo', 0)
        call NS_Row(4, 'etrp', 'etrp', 0, 0)
    elseif n == 7 then
        call IssueImmediateOrder(ns_unit[0], "burrow")
        call IssueImmediateOrder(ns_unit[4], "unroot")
    elseif n == 8 then
        call IssueImmediateOrder(ns_unit[5], "unroot")
    elseif n == 9 then
        call IssuePointOrder(ns_unit[5], "root", GetUnitX(ns_unit[5]), GetUnitY(ns_unit[5]))
    endif
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    call SetCameraPosition(0.0, 150.0)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call IP_Begin(60.0)
endfunction
