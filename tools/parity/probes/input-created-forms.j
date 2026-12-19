// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3213): units a script creates in the second form of
// an ability. West to east, the northern row first.
//   s1  burrowed: Crypt Fiend, Carrion Beetles of level 2 and 3, Barbed Arachnathid; submerged: Myrmidon, Royal Guard,
//       Snap Dragon; Gargoyle in Stone Form
//   s2  Alchemist in Chemical Rage, Robo-Goblin, ethereal and corporeal Spirit Walker, Phoenix Egg, Demon Hunter and
//       Illidan in Metamorphosis, Destroyer
//   s3  the units of s1 ordered back into their first form
// Rows: INV whether an enemy sees the unit as invisible, BACK what the order returned, FORM the type 3 s later.
// globals
//     unit array cf_unit
// endglobals

function CF_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function CF_Unit takes integer i, integer id returns nothing
    set cf_unit[i] = CreateUnit(Player(0), id, -450.0 + 300.0 * I2R(ModuloInteger(i, 4)), 260.0 - 320.0 * I2R(i / 4), 270.0)
    call SetUnitAcquireRange(cf_unit[i], 0.0)
endfunction

function CF_Say takes string what returns nothing
    local integer i = 0
    loop
        exitwhen i > 7
        call IP_Row(what + " " + I2S(i) + " " + UnitId2String(GetUnitTypeId(cf_unit[i])) + " inv=" + CF_B(IsUnitInvisible(cf_unit[i], Player(PLAYER_NEUTRAL_AGGRESSIVE))) + " ord=" + I2S(GetUnitCurrentOrder(cf_unit[i])))
        set i = i + 1
    endloop
endfunction

function CF_Inv takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call CF_Say("INV")
endfunction

function CF_Form takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call CF_Say("FORM")
endfunction

function CF_Back takes integer i, string order returns nothing
    call IP_Row("BACK " + I2S(i) + " " + order + " " + CF_B(IssueImmediateOrder(cf_unit[i], order)))
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    if ip_stage < 3 then
        loop
            exitwhen i > 7
            if cf_unit[i] != null then
                call RemoveUnit(cf_unit[i])
            endif
            set i = i + 1
        endloop
    endif
    if ip_stage == 1 then
        call CF_Unit(0, 'ucrm')
        call CF_Unit(1, 'ucsB')
        call CF_Unit(2, 'ucsC')
        call CF_Unit(3, 'nbnb')
        call CF_Unit(4, 'nmys')
        call CF_Unit(5, 'nnrs')
        call CF_Unit(6, 'nsbs')
        call CF_Unit(7, 'ugrm')
        call TimerStart(CreateTimer(), 1.0, false, function CF_Inv)
    elseif ip_stage == 2 then
        call CF_Unit(0, 'Nalm')
        call CF_Unit(1, 'Nrob')
        call CF_Unit(2, 'ospm')
        call CF_Unit(3, 'ospw')
        call CF_Unit(4, 'hpxe')
        call CF_Unit(5, 'Edmm')
        call CF_Unit(6, 'Eilm')
        call CF_Unit(7, 'ubsp')
        call TimerStart(CreateTimer(), 1.0, false, function CF_Inv)
    elseif ip_stage == 3 then
        loop
            exitwhen i > 3
            call CF_Back(i, "unburrow")
            set i = i + 1
        endloop
        loop
            exitwhen i > 6
            call CF_Back(i, "unsubmerge")
            set i = i + 1
        endloop
        call CF_Back(7, "unstoneform")
        call TimerStart(CreateTimer(), 3.0, false, function CF_Form)
    endif
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1300.0, 0.0)
    call SetCameraPosition(0.0, 60.0)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Rnsb', 1)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call IP_Begin(22.0)
endfunction
