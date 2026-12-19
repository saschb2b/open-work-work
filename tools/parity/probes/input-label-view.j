// SCENE for input-probe.py (#3089, #3086): the label and the bars at other camera distances, over flyers, transports
// and hurt units. One thing stands at the camera's target in every stage (chat line sN).
//   s1 to s9    crates, an item and an enemy Footman, each with the camera 900, 1650 and 2500 away
//   s10 to s19  flyers: Flying Machine, Goblin Zeppelin, Dragonhawk Rider, Hippogryph, Gargoyle, then the first two on
//               the spot 600 further west, then a Footman lifted to 120 and to 240, and a Flying Machine set to 400
//   s20 to s25  an empty Meat Wagon of player 0, of an enemy, an empty Zeppelin, one with two Peasants, an enemy's with
//               two, a Night Elf gold mine without Wisps
//   s26 to s29  Paladins: full, at half life and 40 mana, at 10 life, and an enemy's at half life and 40 mana
//   s30 to s36  labels without a bar: an invulnerable gate and crates, a Goblin Merchant, an enemy's invulnerable Farm
//               and Barracks, a gold mine, a Fountain of Health
//   s37 and s38 debris whose row in DestructableData.slk is not selectable: the Building of the Cityscape, spikes
// Rows beside the lib's: "THING <n> <name> <fly height>", and once "GROUND <dy> <heights from -768 to 768, 256 apart>".
// globals
//     real lv_x = 0.0
//     real lv_y = 0.0
//     unit lv_unit = null
//     destructable lv_dest = null
//     location lv_loc = null
// endglobals

function LV_Flyer takes integer n returns integer
    if n == 10 or n == 15 or n == 19 then
        return 'hgyr'
    elseif n == 11 or n == 16 then
        return 'nzep'
    elseif n == 12 then
        return 'hdhw'
    elseif n == 13 then
        return 'ehip'
    elseif n == 14 then
        return 'ugar'
    endif
    return 'hfoo'
endfunction

function LV_Barless takes integer n returns integer
    if n == 32 then
        return 'ngme'
    elseif n == 33 then
        return 'hhou'
    elseif n == 34 then
        return 'hbar'
    elseif n == 35 then
        return 'ngol'
    endif
    return 'nfoh'
endfunction

function LV_Distance takes integer n returns real
    if n > 9 or ModuloInteger(n, 3) == 2 then
        return 1650.0
    elseif ModuloInteger(n, 3) == 1 then
        return 900.0
    endif
    return 2500.0
endfunction

function LV_Height takes real x, real y returns string
    call MoveLocation(lv_loc, x, y)
    return " " + I2S(R2I(GetLocationZ(lv_loc)))
endfunction

function LV_Load takes unit u returns nothing
    call IssueTargetOrder(u, "load", IP_Make(GetOwningPlayer(u), 'hpea', lv_x + 60.0, lv_y - 60.0, "p1"))
    call TriggerSleepAction(0.6)
    call IssueTargetOrder(u, "load", IP_Make(GetOwningPlayer(u), 'hpea', lv_x - 60.0, lv_y - 60.0, "p2"))
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local real x = lv_x
    local player p = Player(1)
    if lv_dest != null then
        call RemoveDestructable(lv_dest)
        set lv_dest = null
    endif
    if n == 15 or n == 16 then
        set x = x - 600.0
    endif
    call SetCameraPosition(x, lv_y)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, LV_Distance(n), 0.0)
    if n <= 3 or n == 31 then
        set lv_dest = CreateDestructable('LTcr', x, lv_y, 270.0, 1.0, 0)
        call SetDestructableInvulnerable(lv_dest, n == 31)
        return
    elseif n == 30 then
        set lv_dest = CreateDestructable('LTg1', x, lv_y, 270.0, 0.9, 0)
        call SetDestructableInvulnerable(lv_dest, true)
        return
    elseif n == 37 then
        set lv_dest = CreateDestructable('XTbd', x, lv_y, 270.0, 1.0, 0)
        return
    elseif n == 38 then
        set lv_dest = CreateDestructable('DTsp', x, lv_y, 270.0, 1.0, 0)
        return
    elseif n <= 6 then
        call IP_Item('ratf', x, lv_y)
        return
    elseif n == 20 or n == 22 or n == 23 or (n >= 26 and n <= 28) then
        set p = Player(0)
    elseif n == 32 or n == 35 or n == 36 then
        set p = Player(PLAYER_NEUTRAL_PASSIVE)
    endif
    if n <= 9 then
        set lv_unit = IP_Make(p, 'hfoo', x, lv_y, "it")
    elseif n <= 19 then
        set lv_unit = IP_Make(p, LV_Flyer(n), x, lv_y, "it")
    elseif n <= 21 then
        set lv_unit = IP_Make(p, 'umtw', x, lv_y, "it")
    elseif n <= 24 then
        set lv_unit = IP_Make(p, 'nzep', x, lv_y, "it")
    elseif n == 25 then
        set lv_unit = IP_Make(Player(0), 'egol', x, lv_y, "it")
    elseif n >= 30 then
        set lv_unit = IP_Make(p, LV_Barless(n), x, lv_y, "it")
        call SetUnitInvulnerable(lv_unit, true)
    else
        set lv_unit = IP_Make(p, 'Hpal', x, lv_y, "it")
    endif
    call UnitRemoveAbility(lv_unit, 'Aatk')
    if n == 17 or n == 18 then
        call UnitAddAbility(lv_unit, 'Amrf')
        call UnitRemoveAbility(lv_unit, 'Amrf')
        call SetUnitFlyHeight(lv_unit, (n - 16) * 120.0, 0.0)
    elseif n == 19 then
        call SetUnitFlyHeight(lv_unit, 400.0, 0.0)
    elseif n == 23 or n == 24 then
        call LV_Load(lv_unit)
    elseif n == 27 or n == 29 then
        call SetWidgetLife(lv_unit, GetUnitState(lv_unit, UNIT_STATE_MAX_LIFE) / 2.0)
        call SetUnitState(lv_unit, UNIT_STATE_MANA, 40.0)
    elseif n == 28 then
        call SetWidgetLife(lv_unit, 10.0)
    endif
    if n != 23 and n != 24 then
        call PauseUnit(lv_unit, true)
    endif
    call IP_Row("THING " + I2S(n) + " " + GetUnitName(lv_unit) + " " + R2S(GetUnitFlyHeight(lv_unit)))
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = -3
    local integer j
    local string s
    call IP_Clean()
    set lv_x = GetStartLocationX(0)
    set lv_y = GetStartLocationY(0)
    set lv_loc = Location(0.0, 0.0)
    call SetPlayerName(Player(1), "Bravo")
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(lv_x, lv_y)
    loop
        exitwhen i > 3
        set s = "GROUND " + I2S(i * 256)
        set j = -3
        loop
            exitwhen j > 3
            set s = s + LV_Height(lv_x + j * 256.0, lv_y + i * 256.0)
            set j = j + 1
        endloop
        call IP_Row(s)
        set i = i + 1
    endloop
    call IP_Begin(340.0)
endfunction
