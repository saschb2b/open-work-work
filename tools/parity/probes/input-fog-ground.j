// SCENE for input-probe.py (#2205, #2206): what a player sees of Blight and of a deformed ground that is out of sight.
// Three fields lie side by side: the left one stays in sight, the middle one was seen and is in fog, the right one was
// never seen.
//   s1 the ground
//   s2 a disc of Blight on each field
//   s3 the middle and the right field come into sight
//   s4 and go back into fog
//   s5 the Blight of all three is taken away
//   s6 the middle and the right field come into sight
//   s7 both back in fog, the right one unseen again, then a lasting crater in each field
//   s8 the middle and the right field come into sight
//   s9 no crater, both out of sight as at s7, and an enemy Far Seer's Earthquake on the middle field
//   s10 the middle field comes into sight
//   s11 Earthquake over, an ordinary Far Seer's quake on the left field, in sight all the time
// globals
//     real fg_x = 0.0
//     real fg_y = 0.0
//     fogmodifier fg_a = null
//     fogmodifier fg_b = null
//     fogmodifier fg_c = null
//     unit fg_u = null
// endglobals

function FG_Field takes real x returns rect
    return Rect(fg_x + x - 320.0, fg_y - 384.0, fg_x + x + 320.0, fg_y + 512.0)
endfunction

function FG_Blight takes boolean on returns nothing
    call SetBlight(Player(0), fg_x - 704.0, fg_y + 64.0, 256.0, on)
    call SetBlight(Player(0), fg_x, fg_y + 64.0, 256.0, on)
    call SetBlight(Player(0), fg_x + 704.0, fg_y + 64.0, 256.0, on)
endfunction

function FG_Look takes boolean on returns nothing
    if on then
        call FogModifierStart(fg_b)
        call FogModifierStart(fg_c)
    else
        call FogModifierStop(fg_b)
        call FogModifierStop(fg_c)
    endif
endfunction

function FG_Quake takes real x returns nothing
    if fg_u != null then
        call RemoveUnit(fg_u)
    endif
    set fg_u = CreateUnit(Player(1), 'Ofar', fg_x + x, fg_y + 900.0, 270.0)
    call SetHeroLevel(fg_u, 6, false)
    call SelectHeroSkill(fg_u, 'AOeq')
    call SetUnitState(fg_u, UNIT_STATE_MANA, GetUnitState(fg_u, UNIT_STATE_MAX_MANA))
    if IssuePointOrder(fg_u, "earthquake", fg_x + x, fg_y + 64.0) then
        call IP_Row("quake ordered")
    else
        call IP_Row("quake refused")
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    set ip_keep = true
    if ip_stage == 1 then
        call FogEnable(true)
        call FogMaskEnable(true)
        call SetFogStateRect(Player(0), FOG_OF_WAR_FOGGED, FG_Field(0.0), false)
        call FogModifierStart(fg_a)
    elseif ip_stage == 2 then
        call FG_Blight(true)
    elseif ip_stage == 3 then
        call FG_Look(true)
    elseif ip_stage == 4 then
        call FG_Look(false)
    elseif ip_stage == 5 then
        call FG_Blight(false)
    elseif ip_stage == 6 then
        call FG_Look(true)
    elseif ip_stage == 7 then
        call FG_Look(false)
        call SetFogStateRect(Player(0), FOG_OF_WAR_MASKED, FG_Field(704.0), false)
        call TerrainDeformCrater(fg_x - 704.0, fg_y + 64.0, 280.0, 150.0, 1000, true)
        call TerrainDeformCrater(fg_x, fg_y + 64.0, 280.0, 150.0, 1000, true)
        call TerrainDeformCrater(fg_x + 704.0, fg_y + 64.0, 280.0, 150.0, 1000, true)
    elseif ip_stage == 8 then
        call FG_Look(true)
    elseif ip_stage == 9 then
        call FG_Look(false)
        call TerrainDeformStopAll()
        call FG_Quake(0.0)
    elseif ip_stage == 10 then
        call FG_Look(true)
    elseif ip_stage == 11 then
        call FG_Quake(-704.0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set fg_x = 128.0 * R2I(GetStartLocationX(0) / 128.0)
    set fg_y = 128.0 * R2I(GetStartLocationY(0) / 128.0)
    set fg_a = CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, FG_Field(-704.0), false, false)
    set fg_b = CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, FG_Field(0.0), false, false)
    set fg_c = CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, FG_Field(704.0), false, false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(fg_x, fg_y)
    call IP_Begin(90.0)
endfunction
