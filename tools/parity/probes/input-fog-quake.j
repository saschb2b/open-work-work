// SCENE for input-probe.py (#2206): whether a player sees the ground move under an enemy's Earthquake in fog, and which
// deformations of the ground a script can take back.
//   s1 an enemy Far Seer's Earthquake on a field that was seen and is in fog
//   s2 the field comes into sight while it lasts
//   s3 and goes back into fog
//   s4 no Far Seer, the field in sight
//   s5 a lasting crater, a crater of 60 seconds and a ripple of 60 seconds side by side
//   s6 TerrainDeformStopAll
//   s7 TerrainDeformStop on each, the lasting crater too
// globals
//     real fq_x = 0.0
//     real fq_y = 0.0
//     fogmodifier fq_a = null
//     unit fq_u = null
//     terraindeformation fq_d1 = null
//     terraindeformation fq_d2 = null
//     terraindeformation fq_d3 = null
// endglobals

function FQ_Cast takes nothing returns nothing
    call IP_Row("quake begins")
endfunction

function FQ_End takes nothing returns nothing
    call IP_Row("quake ends")
endfunction

function FQ_Quake takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger e = CreateTrigger()
    set fq_u = CreateUnit(Player(1), 'Ofar', fq_x - 704.0, fq_y + 900.0, 270.0)
    call SetHeroLevel(fq_u, 6, false)
    call SelectHeroSkill(fq_u, 'AOeq')
    call SetUnitState(fq_u, UNIT_STATE_MANA, GetUnitState(fq_u, UNIT_STATE_MAX_MANA))
    call TriggerRegisterUnitEvent(t, fq_u, EVENT_UNIT_SPELL_EFFECT)
    call TriggerAddAction(t, function FQ_Cast)
    call TriggerRegisterUnitEvent(e, fq_u, EVENT_UNIT_SPELL_ENDCAST)
    call TriggerAddAction(e, function FQ_End)
    call IssuePointOrder(fq_u, "earthquake", fq_x - 704.0, fq_y + 64.0)
endfunction

function Scene_Stage takes nothing returns nothing
    set ip_keep = true
    if ip_stage == 1 then
        call FogEnable(true)
        call FogMaskEnable(true)
        call SetFogStateRect(Player(0), FOG_OF_WAR_FOGGED, Rect(fq_x - 1200.0, fq_y - 700.0, fq_x + 1200.0, fq_y + 1200.0), false)
        call FQ_Quake()
    elseif ip_stage == 2 then
        call FogModifierStart(fq_a)
    elseif ip_stage == 3 then
        call FogModifierStop(fq_a)
    elseif ip_stage == 4 then
        call RemoveUnit(fq_u)
        call FogModifierStart(fq_a)
    elseif ip_stage == 5 then
        call FogEnable(false)
        call FogMaskEnable(false)
        set fq_d1 = TerrainDeformCrater(fq_x - 640.0, fq_y + 64.0, 280.0, 150.0, 1000, true)
        set fq_d2 = TerrainDeformCrater(fq_x, fq_y + 64.0, 280.0, 150.0, 60000, false)
        set fq_d3 = TerrainDeformRipple(fq_x + 640.0, fq_y + 64.0, 280.0, 100.0, 60000, 1, 1.0, 1.0, 0.0, false)
    elseif ip_stage == 6 then
        call TerrainDeformStopAll()
    elseif ip_stage == 7 then
        call TerrainDeformStop(fq_d1, 500)
        call TerrainDeformStop(fq_d2, 500)
        call TerrainDeformStop(fq_d3, 500)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set fq_x = 128.0 * R2I(GetStartLocationX(0) / 128.0)
    set fq_y = 128.0 * R2I(GetStartLocationY(0) / 128.0)
    set fq_a = CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, Rect(fq_x - 1024.0, fq_y - 384.0, fq_x - 256.0, fq_y + 512.0), false, false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(fq_x, fq_y)
    call IP_Begin(80.0)
endfunction
