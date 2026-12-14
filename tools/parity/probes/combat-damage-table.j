// Combat math: the attack type x defense type table, numeric armor (negative too) and damage types, as script damage
// (UnitDamageTarget) works them out in 1.29.2. One target of each defType (Gryphon small, Peasant medium, Footman
// large, Scout Tower fortified, Paladin hero, Archimonde divine, Priest none), a Spell Breaker (spell immune) and a
// Spirit Walker in Ethereal Form; every target gets 10000 hit points, its armor set by BlzSetUnitArmor, and is topped
// up before each hit. Lines: "dmg <target> <armor> <attacktype> <damagetype> <life lost>", "arm <target> <set> <read>".
// Splice into (4)LostTemple.w3m (tools/oww.py parity, or one retail run with tools/oww.py retail).
// globals
//     unit array cdt_unit
//     string array cdt_name
//     integer cdt_n = 0
//     unit cdt_src = null
// endglobals

function CDT_Add takes integer id, string name returns nothing
    local unit u = CreateUnit(Player(1), id, -4000.0 + 400.0 * cdt_n, -3000.0, 90.0)
    call PauseUnit(u, true)
    call BlzSetUnitMaxHP(u, 10000)
    call SetUnitState(u, UNIT_STATE_LIFE, 10000.0)
    set cdt_unit[cdt_n] = u
    set cdt_name[cdt_n] = name
    set cdt_n = cdt_n + 1
    set u = null
endfunction

function CDT_Hit takes integer i, real armor, integer atk, integer dt, real amount returns nothing
    local unit u = cdt_unit[i]
    local real before
    call BlzSetUnitArmor(u, armor)
    call SetUnitState(u, UNIT_STATE_LIFE, 10000.0)
    set before = GetUnitState(u, UNIT_STATE_LIFE)
    call UnitDamageTarget(cdt_src, u, amount, true, false, ConvertAttackType(atk), ConvertDamageType(dt), WEAPON_TYPE_WHOKNOWS)
    call Preload("PROBE dmg " + cdt_name[i] + " " + R2S(armor) + " " + I2S(atk) + " " + I2S(dt) + " " + R2S(amount) + " " + R2S(before - GetUnitState(u, UNIT_STATE_LIFE)))
    set u = null
endfunction

function CDT_Run takes nothing returns nothing
    local integer i = 0
    local integer a
    local integer d
    local integer k
    local integer array dts
    local real array arms
    set dts[0] = 0
    set dts[1] = 4
    set dts[2] = 5
    set dts[3] = 8
    set dts[4] = 14
    set dts[5] = 22
    set dts[6] = 26
    set dts[7] = 24
    set dts[8] = 12
    loop
        exitwhen i >= cdt_n
        call BlzSetUnitArmor(cdt_unit[i], 3.0)
        call Preload("PROBE arm " + cdt_name[i] + " 3 " + R2S(BlzGetUnitArmor(cdt_unit[i])))
        set a = 0
        loop
            exitwhen a > 6
            set d = 0
            loop
                exitwhen d > 8
                call CDT_Hit(i, 4.0, a, dts[d], 100.0)
                set d = d + 1
            endloop
            call CDT_Hit(i, 0.0, a, 4, 100.0)
            call CDT_Hit(i, -4.0, a, 4, 100.0)
            set a = a + 1
        endloop
        set i = i + 1
    endloop
    // The armor curve on the Footman with a normal attack.
    set arms[0] = -30.0
    set arms[1] = -20.0
    set arms[2] = -10.0
    set arms[3] = -2.5
    set arms[4] = -1.0
    set arms[5] = 0.5
    set arms[6] = 1.0
    set arms[7] = 2.0
    set arms[8] = 7.0
    set arms[9] = 10.0
    set arms[10] = 20.0
    set arms[11] = 50.0
    set arms[12] = 100.0
    set arms[13] = 500.0
    set k = 0
    loop
        exitwhen k > 13
        call CDT_Hit(2, arms[k], 1, 4, 100.0)
        call CDT_Hit(2, arms[k], 1, 4, 7.0)
        call CDT_Hit(2, arms[k], 1, 4, 0.5)
        call Preload("PROBE arm footman " + R2S(arms[k]) + " " + R2S(BlzGetUnitArmor(cdt_unit[2])))
        set k = k + 1
    endloop
    // Small and zero amounts, fractional amounts.
    call CDT_Hit(2, 0.0, 1, 4, 0.0)
    call CDT_Hit(2, 0.0, 1, 4, 0.3)
    call CDT_Hit(2, 20.0, 1, 4, 1.0)
    call CDT_Hit(2, 20.0, 1, 4, 1.5)
    call CDT_Hit(3, 0.0, 5, 4, 12.345)
    call CDT_Hit(3, 0.0, 2, 4, 12.345)
    call Preload("PROBE done S end")
    call PreloadGenEnd("combat-damage-table.txt")
endfunction

function CDT_Ethereal takes nothing returns nothing
    call IssueImmediateOrder(cdt_unit[8], "etherealform")
    call TimerStart(CreateTimer(), 3.0, false, function CDT_Run)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    set cdt_src = CreateUnit(Player(0), 'hfoo', -4000.0, -3600.0, 90.0)
    call PauseUnit(cdt_src, true)
    call CDT_Add('hgry', "gryphon")
    call CDT_Add('hpea', "peasant")
    call CDT_Add('hfoo', "footman")
    call CDT_Add('hwtw', "tower")
    call CDT_Add('Hpal', "paladin")
    call CDT_Add('Uwar', "archimonde")
    call CDT_Add('hmpr', "priest")
    call CDT_Add('hspt', "breaker")
    call CDT_Add('ospw', "walker")
    call PauseUnit(cdt_unit[8], false)
    call TimerStart(CreateTimer(), 1.0, false, function CDT_Ethereal)
endfunction
