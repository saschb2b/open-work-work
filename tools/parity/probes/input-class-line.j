// SCENE for input-probe.py (#3305): the line under a unit's name in the info panel, its level and its class. Chat line
// sN makes the Nth unit of CL_Setup alone and selects it; the script takes the picture.
// Rows: the unit's name, GetUnitLevel and which of the four class types IsUnitType answers (m mechanical, u undead,
// g giant, t tauren).
// globals
//     integer array cl_id
//     integer array cl_owner
//     string array cl_types
//     integer cl_n = 0
//     unit cl_late = null
//     string cl_types_late = ""
// endglobals

// `types`: letters of the class types the script adds, "r" to uproot an Ancient, or "-" to take the undead type. After a
// leading "+" the script does it a second after it selected the unit.
function CL_Add takes integer id, integer owner, string types returns nothing
    set cl_n = cl_n + 1
    set cl_id[cl_n] = id
    set cl_owner[cl_n] = owner
    set cl_types[cl_n] = types
endfunction

function CL_Setup takes nothing returns nothing
    // 1 to 8: a player's own units of each race and class
    call CL_Add('hfoo', 0, "")
    call CL_Add('nzep', 0, "")
    call CL_Add('umtw', 0, "")
    call CL_Add('hmtt', 0, "")
    call CL_Add('emtg', 0, "")
    call CL_Add('otau', 0, "")
    call CL_Add('uske', 0, "")
    call CL_Add('ubsp', 0, "")
    // 9 to 17: creeps of a player, with a class and without
    call CL_Add('nogr', 0, "")
    call CL_Add('ngsp', 0, "")
    call CL_Add('ngir', 0, "")
    call CL_Add('nska', 0, "")
    call CL_Add('ndrl', 0, "")
    call CL_Add('nlur', 0, "")
    call CL_Add('ncat', 0, "")
    call CL_Add('ngst', 0, "")
    call CL_Add('nsoc', 0, "")
    // 18 to 27: the other races
    call CL_Add('nmyr', 0, "")
    call CL_Add('ninf', 0, "")
    call CL_Add('nfel', 0, "")
    call CL_Add('nshe', 0, "")
    call CL_Add('nvil', 0, "")
    call CL_Add('ncgb', 0, "")
    call CL_Add('nlv1', 0, "")
    call CL_Add('nfac', 0, "")
    call CL_Add('nmpe', 0, "")
    call CL_Add('hwat', 0, "")
    // 28 to 34: wards, workers, buildings
    call CL_Add('ohwd', 0, "")
    call CL_Add('osp1', 0, "")
    call CL_Add('uaco', 0, "")
    call CL_Add('hhou', 0, "")
    call CL_Add('uzig', 0, "")
    call CL_Add('ngme', PLAYER_NEUTRAL_PASSIVE, "")
    call CL_Add('nfoh', PLAYER_NEUTRAL_PASSIVE, "")
    // 35 to 41: units of others
    call CL_Add('nogr', PLAYER_NEUTRAL_AGGRESSIVE, "")
    call CL_Add('nshe', PLAYER_NEUTRAL_PASSIVE, "")
    call CL_Add('nzep', 1, "")
    call CL_Add('umtw', 1, "")
    call CL_Add('hfoo', 1, "")
    call CL_Add('nogr', 1, "")
    call CL_Add('nzep', PLAYER_NEUTRAL_AGGRESSIVE, "")
    // 42 to 49: types a script gives and takes
    call CL_Add('hfoo', 0, "m")
    call CL_Add('hfoo', 0, "u")
    call CL_Add('hfoo', 0, "g")
    call CL_Add('hfoo', 0, "t")
    call CL_Add('hfoo', 0, "mu")
    call CL_Add('hfoo', 0, "mugt")
    call CL_Add('nogr', 0, "gt")
    call CL_Add('uske', 0, "-")
    // 50 to 53: two more pairs of types, and the only building of the race creeps
    call CL_Add('hfoo', 0, "mt")
    call CL_Add('nzep', 0, "g")
    call CL_Add('nfgo', 0, "")
    call CL_Add('nfgo', PLAYER_NEUTRAL_AGGRESSIVE, "")
    // 54 to 59: buildings with a class of the script's, and an Ancient of War that stands and that walks
    call CL_Add('nfgo', 0, "m")
    call CL_Add('nfgo', 0, "u")
    call CL_Add('hhou', 0, "g")
    call CL_Add('hhou', 0, "t")
    call CL_Add('eaom', 0, "m")
    call CL_Add('eaom', 0, "mr")
    // 60 and 61: a type that changes while the unit is selected
    call CL_Add('hfoo', 0, "+m")
    call CL_Add('uske', 0, "+-")
endfunction

function CL_Has takes unit u, unittype t, string letter returns string
    if IsUnitType(u, t) then
        return letter
    endif
    return "."
endfunction

function CL_Give takes unit u, string types returns nothing
    local integer i = 0
    local string c
    if types == "-" then
        call UnitRemoveType(u, UNIT_TYPE_UNDEAD)
        return
    endif
    loop
        exitwhen i == StringLength(types)
        set c = SubString(types, i, i + 1)
        if c == "m" then
            call UnitAddType(u, UNIT_TYPE_MECHANICAL)
        elseif c == "u" then
            call UnitAddType(u, UNIT_TYPE_UNDEAD)
        elseif c == "g" then
            call UnitAddType(u, UNIT_TYPE_GIANT)
        elseif c == "t" then
            call UnitAddType(u, UNIT_TYPE_TAUREN)
        elseif c == "r" then
            call IssueImmediateOrder(u, "unroot")
        endif
        set i = i + 1
    endloop
endfunction

function CL_Late takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call CL_Give(cl_late, cl_types_late)
    call IP_Row("late " + GetUnitName(cl_late) + " " + CL_Has(cl_late, UNIT_TYPE_MECHANICAL, "m") + CL_Has(cl_late, UNIT_TYPE_UNDEAD, "u"))
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local unit u
    call IP_Clean()
    set u = CreateUnit(Player(cl_owner[n]), cl_id[n], GetStartLocationX(0), GetStartLocationY(0), 270.0)
    set ip_made[ip_mades] = IP_Tag(u, "u")
    set ip_mades = ip_mades + 1
    call SetUnitInvulnerable(u, true)
    if SubString(cl_types[n], 0, 1) == "+" then
        set cl_late = u
        set cl_types_late = SubString(cl_types[n], 1, StringLength(cl_types[n]))
        call TimerStart(CreateTimer(), 1.0, false, function CL_Late)
    else
        call CL_Give(u, cl_types[n])
    endif
    call ClearSelection()
    call SelectUnit(u, true)
    call IP_Row(I2S(n) + " " + GetUnitName(u) + " of " + I2S(cl_owner[n]) + " level " + I2S(GetUnitLevel(u)) + " " + CL_Has(u, UNIT_TYPE_MECHANICAL, "m") + CL_Has(u, UNIT_TYPE_UNDEAD, "u") + CL_Has(u, UNIT_TYPE_GIANT, "g") + CL_Has(u, UNIT_TYPE_TAUREN, "t"))
    set u = null
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call CL_Setup()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(200.0)
endfunction
