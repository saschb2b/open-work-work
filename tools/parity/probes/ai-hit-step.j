// Which of a computer's units steps back from a blow, and how far (SetUnitsFlee, SetHeroesFlee; #3395).
// Points are relative to the computer's start location, where its Town Hall stands. The home of its captains is
// (-600,350). Each scene makes six units there. 4 s later they are put 200 apart on a line, each gets its life, an enemy
// is made south of it and strikes it once for 5, all in one instant. The enemies are removed 1 s later. A unit's life and
// what strikes it from how far:
//   1  Footman 409, 411, Knight 609, 611: a Footman from 100; Knight 611: a Footman on Hold Position; Gargoyle 410, all
//      it has: a Rifleman from 300
//   2  Footman 405, 205, Rifleman 405, Knight 505, Footman 100: a Rifleman from 300; Footman 100: a Footman on its spot
//   3  Footman 350, Rifleman 350, Footman 205: a Gryphon Rider from 300; a Footman without its attack 350, a Peasant 200,
//      a Rifleman 350: a Footman from 100
//   4  Mortar Team 350, Rifleman 450, Footman 205, 405, Mortar Team 205, Archmage 440: a Guard Tower from about 500
//   5  Mountain King 405: a Footman; 405, 505: a Rifleman; 230: a Footman; Archmage 440: a Mountain King; 440: a Footman
//   6  Archmage 195, Mountain King 340, Paladin 210: a Footman; Mountain King 100: a Footman 300 off who does not strike;
//      Mountain King 605: a Footman; 605: a Rifleman
//   7  all by a Footman. A Footman released with RemoveGuardPosition 100; a Peasant 100 that repairs the Town Hall; a
//      Wisp 110; a Water Elemental 100; a Footman 100, not struck but hurt by a spell; a Footman 100 walking under "move"
//   8  both policies off. Mountain King 100: a Gryphon Rider; Footman 100, Mountain King 100, a Footman without its attack
//      100: a Footman; Rifleman 405: a Rifleman; Archmage 440: a Mountain King
// Rows: every order a unit gets from that instant until the enemies are gone, a point as its distance and direction.
// Run with: python3 tools/oww.py parity ai-hit-step --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-hit-step.ai=tools/parity/probes/ai-hit-step.ai
// globals
//     integer ht_scene = 1
//     integer ht_step = 0
//     unit array ht_unit
//     unit array ht_foe
//     integer array ht_who
//     real array ht_life
//     integer array ht_by
//     real array ht_off
//     unit ht_hall = null
//     real ht_x = 0.0
//     real ht_y = 0.0
//     boolean ht_on = false
// endglobals

function HT_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if u != ht_hall then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function HT_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(ht_scene) + " " + s)
endfunction

function HT_Name takes integer id returns string
    if id == 'hfoo' then
        return "Footman"
    elseif id == 'hkni' then
        return "Knight"
    elseif id == 'hrif' then
        return "Rifleman"
    elseif id == 'hgry' then
        return "Gryphon Rider"
    elseif id == 'hgtw' then
        return "Guard Tower"
    elseif id == 'hmtm' then
        return "Mortar Team"
    elseif id == 'hpea' then
        return "Peasant"
    elseif id == 'Hmkg' then
        return "Mountain King"
    elseif id == 'Hamg' then
        return "Archmage"
    elseif id == 'Hpal' then
        return "Paladin"
    elseif id == 'ewsp' then
        return "Wisp"
    elseif id == 'hwat' then
        return "Water Elemental"
    elseif id == 'ugar' then
        return "Gargoyle"
    endif
    return "?"
endfunction

function HT_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 6 or u == ht_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function HT_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = HT_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    local real x = 0.0
    local real y = 0.0
    if i > 6 or not ht_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set x = GetOrderPointX() - GetUnitX(GetTriggerUnit())
        set y = GetOrderPointY() - GetUnitY(GetTriggerUnit())
        set s = s + " " + I2S(R2I(SquareRoot(x * x + y * y) + 0.5)) + " on, at " + I2S(R2I(Atan2(y, x) * 57.29578 + 0.5))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = s + " at a widget"
    endif
    call HT_Row(s)
endfunction

function HT_Set takes integer i, integer who, real life, integer by, real off returns nothing
    set ht_who[i] = who
    set ht_life[i] = life
    set ht_by[i] = by
    set ht_off[i] = off
endfunction

function HT_Cases takes nothing returns nothing
    if ht_scene == 1 then
        call HT_Set(1, 'hfoo', 409.0, 'hfoo', 100.0)
        call HT_Set(2, 'hfoo', 411.0, 'hfoo', 100.0)
        call HT_Set(3, 'hkni', 609.0, 'hfoo', 100.0)
        call HT_Set(4, 'hkni', 611.0, 'hfoo', 100.0)
        call HT_Set(5, 'hkni', 611.0, 'hfoo', 100.0)
        call HT_Set(6, 'ugar', 410.0, 'hrif', 300.0)
    elseif ht_scene == 2 then
        call HT_Set(1, 'hfoo', 405.0, 'hrif', 300.0)
        call HT_Set(2, 'hfoo', 205.0, 'hrif', 300.0)
        call HT_Set(3, 'hrif', 405.0, 'hrif', 300.0)
        call HT_Set(4, 'hkni', 505.0, 'hrif', 300.0)
        call HT_Set(5, 'hfoo', 100.0, 'hrif', 300.0)
        call HT_Set(6, 'hfoo', 100.0, 'hfoo', 0.0)
    elseif ht_scene == 3 then
        call HT_Set(1, 'hfoo', 350.0, 'hgry', 300.0)
        call HT_Set(2, 'hrif', 350.0, 'hgry', 300.0)
        call HT_Set(3, 'hfoo', 205.0, 'hgry', 300.0)
        call HT_Set(4, 'hfoo', 350.0, 'hfoo', 100.0)
        call HT_Set(5, 'hpea', 200.0, 'hfoo', 100.0)
        call HT_Set(6, 'hrif', 350.0, 'hfoo', 100.0)
    elseif ht_scene == 4 then
        call HT_Set(1, 'hmtm', 350.0, 'hgtw', 500.0)
        call HT_Set(2, 'hrif', 450.0, 'hgtw', 500.0)
        call HT_Set(3, 'hfoo', 205.0, 'hgtw', 500.0)
        call HT_Set(4, 'hfoo', 405.0, 'hgtw', 500.0)
        call HT_Set(5, 'hmtm', 205.0, 'hgtw', 500.0)
        call HT_Set(6, 'Hamg', 440.0, 'hgtw', 500.0)
    elseif ht_scene == 5 then
        call HT_Set(1, 'Hmkg', 405.0, 'hfoo', 100.0)
        call HT_Set(2, 'Hmkg', 405.0, 'hrif', 300.0)
        call HT_Set(3, 'Hmkg', 505.0, 'hrif', 300.0)
        call HT_Set(4, 'Hmkg', 230.0, 'hfoo', 100.0)
        call HT_Set(5, 'Hamg', 440.0, 'Hmkg', 100.0)
        call HT_Set(6, 'Hamg', 440.0, 'hfoo', 100.0)
    elseif ht_scene == 6 then
        call HT_Set(1, 'Hamg', 195.0, 'hfoo', 100.0)
        call HT_Set(2, 'Hmkg', 340.0, 'hfoo', 100.0)
        call HT_Set(3, 'Hpal', 210.0, 'hfoo', 100.0)
        call HT_Set(4, 'Hmkg', 100.0, 'hfoo', 300.0)
        call HT_Set(5, 'Hmkg', 605.0, 'hfoo', 100.0)
        call HT_Set(6, 'Hmkg', 605.0, 'hrif', 300.0)
    elseif ht_scene == 7 then
        call HT_Set(1, 'hfoo', 100.0, 'hfoo', 100.0)
        call HT_Set(2, 'hpea', 100.0, 'hfoo', 100.0)
        call HT_Set(3, 'ewsp', 110.0, 'hfoo', 100.0)
        call HT_Set(4, 'hwat', 100.0, 'hfoo', 100.0)
        call HT_Set(5, 'hfoo', 100.0, 'hfoo', 100.0)
        call HT_Set(6, 'hfoo', 100.0, 'hfoo', 100.0)
    else
        call HT_Set(1, 'Hmkg', 100.0, 'hgry', 300.0)
        call HT_Set(2, 'hfoo', 100.0, 'hfoo', 100.0)
        call HT_Set(3, 'Hmkg', 100.0, 'hfoo', 100.0)
        call HT_Set(4, 'hfoo', 100.0, 'hfoo', 100.0)
        call HT_Set(5, 'hrif', 405.0, 'hrif', 300.0)
        call HT_Set(6, 'Hamg', 440.0, 'Hmkg', 100.0)
    endif
endfunction

function HT_Make takes nothing returns nothing
    local integer i = 1
    call HT_Cases()
    loop
        exitwhen i > 6
        set ht_unit[i] = CreateUnit(Player(1), ht_who[i], ht_x - 600.0 + 60.0 * (i - 3), ht_y + 350.0, 180.0)
        if (ht_scene == 3 or ht_scene == 8) and i == 4 then
            call UnitRemoveAbility(ht_unit[i], 'Aatk')
        endif
        set i = i + 1
    endloop
endfunction

function HT_Strike takes nothing returns nothing
    local integer i = 1
    local real x
    local string s
    loop
        exitwhen i > 6
        set x = ht_x - 1300.0 + 200.0 * i
        call SetUnitX(ht_unit[i], x)
        call SetUnitY(ht_unit[i], ht_y + 350.0)
        set ht_foe[i] = CreateUnit(Player(0), ht_by[i], x, ht_y + 350.0 - ht_off[i], 90.0)
        if ht_by[i] != 'hgtw' then
            call SetUnitX(ht_foe[i], x)
            call SetUnitY(ht_foe[i], ht_y + 350.0 - ht_off[i])
        endif
        set i = i + 1
    endloop
    if ht_scene == 1 then
        call IssueImmediateOrder(ht_foe[5], "holdposition")
    elseif ht_scene == 7 then
        call RemoveGuardPosition(ht_unit[1])
        call SetWidgetLife(ht_hall, 1000.0)
        call IssueTargetOrder(ht_unit[2], "repair", ht_hall)
        call IssuePointOrder(ht_unit[6], "move", ht_x - 1300.0, ht_y + 350.0)
    endif
    set ht_on = true
    set i = 1
    loop
        exitwhen i > 6
        call SetWidgetLife(ht_unit[i], ht_life[i])
        set s = I2S(i) + ", a " + HT_Name(ht_who[i]) + " at " + I2S(R2I(ht_life[i]))
        if ht_scene == 6 and i == 4 then
            call HT_Row(s + ", is not struck")
        elseif ht_scene == 7 and i == 5 then
            call HT_Row(s + ", is hurt by a " + HT_Name(ht_by[i]) + "'s spell")
            call UnitDamageTarget(ht_foe[i], ht_unit[i], 5.0, false, false, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC, WEAPON_TYPE_WHOKNOWS)
        else
            call HT_Row(s + ", is struck by a " + HT_Name(ht_by[i]))
            call UnitDamageTarget(ht_foe[i], ht_unit[i], 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        endif
        set i = i + 1
    endloop
    call HT_Row("that was the instant")
endfunction

// Half seconds since the scene began.
function HT_Step takes nothing returns nothing
    local integer t = ht_step
    set ht_step = ht_step + 1
    if t == 0 then
        if ht_scene > 8 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-hit-step.txt")
            return
        endif
        if ht_scene == 8 then
            call CommandAI(Player(1), 1, 0)
        endif
        call HT_Make()
    elseif t == 8 then
        call HT_Strike()
    elseif t == 10 then
        set ht_on = false
        call HT_Clear(Player(0))
        call HT_Clear(Player(1))
    elseif t == 12 then
        set ht_scene = ht_scene + 1
        set ht_step = 0
    endif
endfunction

function HT_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.5, true, function HT_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set ht_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ht_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    call PreloadGenClear()
    call PreloadGenStart()
    call HT_Clear(Player(0))
    call HT_Clear(Player(1))
    call HT_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set ht_hall = CreateUnit(Player(1), 'htow', ht_x, ht_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function HT_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-hit-step.ai")
    call TimerStart(CreateTimer(), 3.0, false, function HT_First)
endfunction
