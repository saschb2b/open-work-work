// SCENE for input-probe.py (#3074): what a map's corpses look like. One stage, seen from close above: in the upper row
// the corpses of CreateCorpse (Footman, Ghoul, Grunt, Paladin), in the lower row a Footman and a Grunt of Blizzard.j's
// CreatePermanentCorpseLocBJ as flesh, then both as bones. A living Footman stands at the right for the size.
// globals
// endglobals

function Cps_Keep takes unit u returns nothing
    set ip_made[ip_mades] = u
    set ip_mades = ip_mades + 1
endfunction

function Cps_Corpse takes integer id, real x, real y returns nothing
    local unit u = CreateCorpse(Player(0), id, x, y, 270.0)
    call Cps_Keep(u)
    call IP_Row("CORPSE " + UnitId2String(id) + " " + UnitId2String(GetUnitTypeId(u)))
    set u = null
endfunction

function Cps_Permanent takes integer style, integer id, real x, real y returns nothing
    local location l = Location(x, y)
    call Cps_Keep(CreatePermanentCorpseLocBJ(style, id, Player(0), l, 270.0))
    call RemoveLocation(l)
    set l = null
endfunction

function Scene_Stage takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000.0, 0.0)
    call SetCameraPosition(x, y)
    call ClearTextMessages()
    call TriggerSleepAction(1.0)
    call IP_Make(Player(0), 'hfoo', x + 420.0, y + 100.0, "footman")
    call Cps_Corpse('hfoo', x - 300.0, y + 150.0)
    call Cps_Corpse('ugho', x - 130.0, y + 150.0)
    call Cps_Corpse('ogru', x + 40.0, y + 150.0)
    call Cps_Corpse('Hpal', x + 210.0, y + 150.0)
    call Cps_Permanent(bj_CORPSETYPE_FLESH, 'hfoo', x - 300.0, y - 60.0)
    call Cps_Permanent(bj_CORPSETYPE_FLESH, 'ogru', x - 130.0, y - 60.0)
    call Cps_Permanent(bj_CORPSETYPE_BONE, 'hfoo', x + 40.0, y - 60.0)
    call Cps_Permanent(bj_CORPSETYPE_BONE, 'ogru', x + 210.0, y - 60.0)
    call IP_Row("GO")
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call PanCameraToTimed(GetStartLocationX(0), GetStartLocationY(0), 0.0)
    call IP_Begin(60.0)
endfunction
