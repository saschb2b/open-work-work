// SCENE for input-probe.py (#3125, #3124): the green or red number beside a selected unit's damage in the info panel,
// and the damage of its hits. Each stage makes one unit and gives it a bonus; the carriers stand beside it.
//   s1  Footman (11 + 1d2) under ACac, 10%          s11 Footman under A000 and Aakb: 20 flat and 10%
//   s2  Knight (28 + 2d5) under A002, 30%           s12 Footman under A000 and A001: 20 and 10 flat
//   s3  Mortar Team (51 + 1d13) under A002          s13 Footman under A001 and Aakb: 10 flat and 10%, one buff
//   s4  Catapult (71 + 1d18) under ACac             s14 Knight after Cripple, -50%
//   s5  Rifleman (16 + 2d4) under ACac and Aakb     s15 Knight after Howl of Terror, -30%
//   s6  Knight after Roar, 25%                      s16 Knight after Roar under A002
//   s7  Knight after Soul Burn, -50%                s17 Mortar Team after Howl of Terror
//   s8  Knight after Inner Fire, 10%                s18 Catapult after Howl of Terror
//   s9  Paladin with Claws of Attack +12, A002      s19 Paladin with Claws of Attack +12 after Howl of Terror
//   s10 Footman under A000, 20 flat                 s20 Paladin with Claws of Attack +12 after Inner Fire
//   s21, s22, s23 Footman after Howl of Terror of rank 1, 2, 3
// Custom abilities, in the map given as --stock:
//   maptool -objects "(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -new ACac -new Aakb -new Aakb
//     -obj A000.Cac1:1=20 -obj A000.Ear4:1=1 -obj A001.Akb1:1=10 -obj A001.Ear4:1=1 -obj A002.Akb1:1=0.3 -save bonus.w3m
// HIT rows give what the hits of s6 to s15 and s19 on deal to a Peasant (armor 0; x1.5, a Hero's x1) once the picture
// is taken.
// globals
//     real db_x = 0.0
//     real db_y = 0.0
//     unit db_unit = null
//     unit db_dummy = null
//     integer db_hits = 0
// endglobals

function DB_Near takes integer p, integer id, real dx, real dy, string name returns unit
    return IP_Make(Player(p), id, db_x + dx, db_y + dy, name)
endfunction

function DB_Unit takes integer id returns nothing
    set db_unit = DB_Near(0, id, 0.0, 0.0, "unit")
    call SelectUnit(db_unit, true)
endfunction

function DB_Carrier takes integer abil, real dx returns nothing
    local unit u = DB_Near(0, 'hpea', dx, 150.0, "carrier")
    call UnitAddAbility(u, abil)
endfunction

function DB_Hit takes nothing returns nothing
    set db_hits = db_hits + 1
    if db_hits < 9 then
        call IP_Row("HIT " + I2S(ip_stage) + " " + R2SW(GetEventDamage(), 1, 3))
    endif
    call SetWidgetLife(db_dummy, 220.0)
endfunction

// The hits: at a Peasant healed after each, once the picture is taken.
function DB_Fight takes nothing returns nothing
    local trigger t = CreateTrigger()
    set db_hits = 0
    set db_dummy = DB_Near(1, 'hpea', 0.0, -120.0, "dummy")
    call TriggerRegisterUnitEvent(t, db_dummy, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function DB_Hit)
    call IssueTargetOrder(db_unit, "attack", db_dummy)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local unit u
    call ClearTextMessages()
    if n == 1 then
        call DB_Unit('hfoo')
        call DB_Carrier('ACac', 200.0)
    elseif n == 2 then
        call DB_Unit('hkni')
        call DB_Carrier('A002', 200.0)
    elseif n == 3 then
        call DB_Unit('hmtm')
        call DB_Carrier('A002', 200.0)
    elseif n == 4 then
        call DB_Unit('ocat')
        call DB_Carrier('ACac', 200.0)
    elseif n == 5 then
        call DB_Unit('hrif')
        call DB_Carrier('ACac', 200.0)
        call DB_Carrier('Aakb', -200.0)
    elseif n == 6 or n == 16 then
        call DB_Unit('hkni')
        set u = DB_Near(0, 'edoc', 200.0, 150.0, "druid")
        call UnitAddAbility(u, 'Aroa')
        call IssueImmediateOrder(u, "roar")
        if n == 16 then
            call DB_Carrier('A002', -200.0)
        endif
    elseif n == 7 then
        call DB_Unit('hkni')
        set u = DB_Near(1, 'Nfir', 300.0, 150.0, "firelord")
        call SelectHeroSkill(u, 'ANso')
        call IssueTargetOrder(u, "soulburn", db_unit)
    elseif n == 8 or n == 20 then
        if n == 8 then
            call DB_Unit('hkni')
        else
            call DB_Unit('Hpal')
            call UnitAddItemById(db_unit, 'ratc')
        endif
        set u = DB_Near(0, 'hmpr', 200.0, 150.0, "priest")
        call IssueTargetOrder(u, "innerfire", db_unit)
    elseif n == 9 then
        call DB_Unit('Hpal')
        call UnitAddItemById(db_unit, 'ratc')
        call DB_Carrier('A002', 200.0)
    elseif n == 10 then
        call DB_Unit('hfoo')
        call DB_Carrier('A000', 200.0)
    elseif n == 11 then
        call DB_Unit('hfoo')
        call DB_Carrier('A000', 200.0)
        call DB_Carrier('Aakb', -200.0)
    elseif n == 12 then
        call DB_Unit('hfoo')
        call DB_Carrier('A000', 200.0)
        call DB_Carrier('A001', -200.0)
    elseif n == 13 then
        call DB_Unit('hfoo')
        call DB_Carrier('A001', 200.0)
        call DB_Carrier('Aakb', -200.0)
    elseif n == 14 then
        call DB_Unit('hkni')
        set u = DB_Near(1, 'unec', 300.0, 150.0, "necromancer")
        call SetUnitState(u, UNIT_STATE_MANA, 200.0)
        call IssueTargetOrder(u, "cripple", db_unit)
    elseif n == 15 or n >= 17 then
        if n == 15 then
            call DB_Unit('hkni')
        elseif n == 17 then
            call DB_Unit('hmtm')
        elseif n == 18 then
            call DB_Unit('ocat')
        elseif n > 20 then
            call DB_Unit('hfoo')
        else
            call DB_Unit('Hpal')
            call UnitAddItemById(db_unit, 'ratc')
        endif
        set u = DB_Near(1, 'Nplh', 300.0, 150.0, "pitlord")
        call SetHeroLevel(u, 5, false)
        call SelectHeroSkill(u, 'ANht')
        if n > 21 then
            call SelectHeroSkill(u, 'ANht')
        endif
        if n > 22 then
            call SelectHeroSkill(u, 'ANht')
        endif
        call IssueImmediateOrder(u, "howlofterror")
    endif
    call SetCameraPosition(db_x, db_y)
    if n >= 6 and n != 16 and n != 17 and n != 18 then
        call TimerStart(CreateTimer(), 3.5, false, function DB_Fight)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set db_x = GetStartLocationX(0)
    set db_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(1), 'Rune', 2)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetCameraPosition(db_x, db_y)
    call IP_Begin(175.0)
endfunction
