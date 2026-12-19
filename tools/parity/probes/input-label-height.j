// SCENE for input-probe.py (#3089, #3086): how high the label and the bars stand over a unit, an item or a breakable
// object, and how wide the bars are. One thing stands at the camera's target in every stage (chat line sN).
//   s1 to s30   units: an enemy's (the label over the bar), but s21 own, s13 and s18 neutral
//   s31 to s40  items     s41 to s52  breakable objects
// Row beside the lib's: "THING <n> <name>".
// globals
//     real lh_x = 0.0
//     real lh_y = 0.0
//     unit lh_unit = null
//     destructable lh_dest = null
// endglobals

function LH_Unit takes integer n returns integer
    if n == 1 or n == 19 or n == 21 then
        return 'hfoo'
    elseif n == 2 then
        return 'Hpal'
    elseif n == 3 then
        return 'hkni'
    elseif n == 4 or n == 20 then
        return 'hgry'
    elseif n == 5 then
        return 'hpea'
    elseif n == 6 then
        return 'hmtm'
    elseif n == 7 then
        return 'hmpr'
    elseif n == 8 then
        return 'ogru'
    elseif n == 9 then
        return 'otau'
    elseif n == 10 then
        return 'uabo'
    elseif n == 11 then
        return 'ugho'
    elseif n == 12 then
        return 'edry'
    elseif n == 13 then
        return 'nshe'
    elseif n == 14 then
        return 'hhou'
    elseif n == 15 then
        return 'hbar'
    elseif n == 16 then
        return 'htow'
    elseif n == 17 then
        return 'hgtw'
    elseif n == 18 then
        return 'ngol'
    elseif n == 22 then
        return 'ugar'
    elseif n == 23 then
        return 'umtw'
    elseif n == 24 then
        return 'nogr'
    elseif n == 25 then
        return 'nmrl'
    elseif n == 26 then
        return 'ohwd'
    elseif n == 27 then
        return 'ewsp'
    elseif n == 28 then
        return 'echm'
    elseif n == 29 then
        return 'emtg'
    endif
    return 'ubsp'
endfunction

function LH_Item takes integer n returns integer
    if n == 31 then
        return 'ratf'
    elseif n == 32 then
        return 'phea'
    elseif n == 33 then
        return 'rhe1'
    elseif n == 34 then
        return 'tkno'
    elseif n == 35 then
        return 'gold'
    elseif n == 36 then
        return 'whwd'
    elseif n == 37 then
        return 'rspd'
    elseif n == 38 then
        return 'lmbr'
    elseif n == 39 then
        return 'soul'
    endif
    return 'ankh'
endfunction

function LH_Dest takes integer n returns integer
    if n <= 43 then
        return 'LTbr'
    elseif n == 44 then
        return 'LTcr'
    elseif n == 45 then
        return 'LTex'
    elseif n == 46 then
        return 'LTg1'
    elseif n == 47 then
        return 'DTrc'
    elseif n == 48 then
        return 'LTba'
    elseif n == 49 then
        return 'LOcg'
    elseif n == 50 then
        return 'DTlv'
    elseif n == 51 then
        return 'DTes'
    endif
    return 'ITig'
endfunction

function LH_Scale takes integer n returns real
    if n == 42 then
        return 1.2
    elseif n == 43 then
        return 2.0
    elseif n == 46 then
        return 0.9
    endif
    return 1.0
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local player p = Player(1)
    if lh_dest != null then
        call RemoveDestructable(lh_dest)
        set lh_dest = null
    endif
    if n <= 30 then
        if n == 21 then
            set p = Player(0)
        elseif n == 13 or n == 18 then
            set p = Player(PLAYER_NEUTRAL_PASSIVE)
        endif
        set lh_unit = IP_Make(p, LH_Unit(n), lh_x, lh_y, "it")
        call UnitRemoveAbility(lh_unit, 'Aatk')
        call PauseUnit(lh_unit, true)
        if n == 19 then
            call SetUnitScale(lh_unit, 2.0, 2.0, 2.0)
        elseif n == 20 then
            call SetUnitFlyHeight(lh_unit, 0.0, 0.0)
        endif
        call IP_Row("THING " + I2S(n) + " " + GetUnitName(lh_unit))
    elseif n <= 40 then
        call IP_Row("THING " + I2S(n) + " " + GetItemName(IP_Item(LH_Item(n), lh_x, lh_y)))
    else
        set lh_dest = CreateDestructable(LH_Dest(n), lh_x, lh_y, 270.0, LH_Scale(n), 0)
        call IP_Row("THING " + I2S(n) + " " + GetDestructableName(lh_dest))
    endif
    call SetCameraPosition(lh_x, lh_y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set lh_x = GetStartLocationX(0)
    set lh_y = GetStartLocationY(0)
    call SetPlayerName(Player(1), "Bravo")
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(lh_x, lh_y)
    call IP_Begin(340.0)
endfunction
