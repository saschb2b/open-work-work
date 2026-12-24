// SCENE for input-probe.py on a flat map (#3209): the ground texture under a building that stands at the start, that comes
// out of the fog for the first time, that is built and cancelled, and under an Ancient that uproots and roots. From straight
// above; the buildings have vertex alpha 0, which leaves their ground textures whole. The figures below them are the stage
// and the seconds since it began, as the picture was taken.
//   s0  the map's start: a Farm, a Town Hall and an Ancient of War of the player's
//   s1  an enemy's Farm, Barracks, Town Hall and Ancient, as old as the map, never seen: a Footman comes beside them
//   s2  the Ancient uproots       s3  it roots where it was
//   s4  a Peasant builds a Barracks in the gap    s5  the site is cancelled
//   s6  the Farm of the start is removed, the Town Hall of the start is killed
// globals
//     unit array gf_unit
//     unit gf_peasant = null
//     texttag gf_tag = null
//     timer gf_clock = null
//     group gf_group = null
// endglobals

function GF_Tick takes nothing returns nothing
    call SetTextTagText(gf_tag, I2S(ip_stage) + "  " + R2SW(TimerGetElapsed(gf_clock), 1, 2), 0.06)
endfunction

function GF_One takes integer i, integer id, player p, real y returns nothing
    set gf_unit[i] = CreateUnit(p, id, -704.0 + 448.0 * I2R(ModuloInteger(i, 4)), y, 270.0)
    call SetUnitVertexColor(gf_unit[i], 255, 255, 255, 0)
endfunction

function GF_View takes real y returns nothing
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    call SetCameraPosition(0.0, y)
    call SetTextTagPos(gf_tag, -200.0, y - 420.0, 0.0)
endfunction

function GF_Site takes nothing returns nothing
    local unit w = GetEnumUnit()
    if GetUnitTypeId(w) == 'hbar' then
        call SetUnitVertexColor(w, 255, 255, 255, 0)
        if ip_stage == 5 then
            call IssueImmediateOrderById(w, 851976)
        endif
    endif
endfunction

function GF_Sites takes nothing returns nothing
    call GroupEnumUnitsOfPlayer(gf_group, Player(0), null)
    call ForGroup(gf_group, function GF_Site)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    call ClearSelection()
    if n == 1 then
        call GF_View(2472.0)
        call CreateUnit(Player(0), 'hfoo', 0.0, 2272.0, 90.0)
    elseif n == 2 then
        call GF_View(0.0)
        call IssueImmediateOrder(gf_unit[3], "unroot")
    elseif n == 3 then
        call IssuePointOrder(gf_unit[3], "root", GetUnitX(gf_unit[3]), GetUnitY(gf_unit[3]))
    elseif n == 4 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        set gf_peasant = CreateUnit(Player(0), 'hpea', -256.0, -160.0, 90.0)
        call SetUnitVertexColor(gf_peasant, 255, 255, 255, 0)
        call IssueBuildOrderById(gf_peasant, 'hbar', -256.0, 128.0)
        call TimerStart(CreateTimer(), 0.02, true, function GF_Sites)
    elseif n == 5 then
        call GF_Sites()
    elseif n == 6 then
        call RemoveUnit(gf_unit[0])
        call KillUnit(gf_unit[2])
    endif
    call TimerStart(gf_clock, 1000.0, false, null)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_SHARED_VISION, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_VISION, false)
    set gf_group = CreateGroup()
    set gf_tag = CreateTextTag()
    call SetTextTagVisibility(gf_tag, true)
    set gf_clock = CreateTimer()
    call TimerStart(gf_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function GF_Tick)
    call GF_One(0, 'hhou', Player(0), 128.0)
    call GF_One(2, 'htow', Player(0), 128.0)
    call GF_One(3, 'eaom', Player(0), 128.0)
    call GF_One(4, 'hhou', Player(1), 2600.0)
    call GF_One(5, 'hbar', Player(1), 2600.0)
    call GF_One(6, 'htow', Player(1), 2600.0)
    call GF_One(7, 'eaom', Player(1), 2600.0)
    call GF_View(0.0)
    call IP_Begin(140.0)
    call FogEnable(true)
    call FogMaskEnable(true)
endfunction
