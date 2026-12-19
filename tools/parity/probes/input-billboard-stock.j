// SCENE for input-probe.py (#3145): stock models with parts that turn to the camera about one axis.
//   s1   four arrows at eight headings: about x, about y, about y under a helper, about x   s2  from another side
//   s3   light columns, flags, thorns and plants, about z                                   s4  from another side
// globals
//     boolean bs_made = false
//     string array bs_model
// endglobals

function Scene_Put takes string model, real x, real y, real z, real heading returns nothing
    local effect e = AddSpecialEffect(model, x, y)
    call BlzSetSpecialEffectZ(e, z)
    call BlzSetSpecialEffectRoll(e, heading)
endfunction

function Scene_Make takes nothing returns nothing
    local integer r = 0
    local integer c
    set bs_model[0] = "Abilities\\Weapons\\GuardTowerMissile\\GuardTowerMissile.mdl"
    set bs_model[1] = "Abilities\\Weapons\\ColdArrow\\ColdArrowMissile.mdl"
    set bs_model[2] = "Abilities\\Weapons\\SearingArrow\\SearingArrowMissile.mdl"
    set bs_model[3] = "Abilities\\Weapons\\Arrow\\ArrowMissile.mdl"
    set bs_model[4] = "Abilities\\Spells\\Orc\\Purge\\PurgeBuffTarget.mdl"
    set bs_model[5] = "Abilities\\Spells\\Human\\DevotionAura\\DevotionAura.mdl"
    set bs_model[6] = "Abilities\\Spells\\Orc\\Voodoo\\VoodooAura.mdl"
    set bs_model[7] = "Abilities\\Spells\\Other\\SoulBurn\\SoulBurnbuff.mdl"
    set bs_model[8] = "UI\\Feedback\\RallyPoint\\RallyPoint.mdl"
    set bs_model[9] = "UI\\Feedback\\WaypointFlags\\OrcWaypointFlag.mdl"
    set bs_model[10] = "Objects\\InventoryItems\\BattleStandard\\BattleStandard.mdl"
    set bs_model[11] = "Buildings\\Other\\Frostmourne\\Frostmourne.mdl"
    set bs_model[12] = "Doodads\\Felwood\\Plants\\Felwood_Thorns\\Felwood_Thorns0.mdl"
    set bs_model[13] = "Doodads\\Northrend\\Plants\\North_Thorns\\North_Thorns1.mdl"
    set bs_model[14] = "Doodads\\Ruins\\Water\\Seaweed0\\Seaweed00.mdl"
    set bs_model[15] = "Doodads\\LordaeronSummer\\Props\\SkullonStick\\SkullonStick1.mdl"
    loop
        exitwhen r > 3
        set c = 0
        loop
            exitwhen c > 7
            call Scene_Put(bs_model[r], (c - 3.5) * 130.0, (1.5 - r) * 130.0, 80.0, c * 0.7853982)
            set c = c + 1
        endloop
        set r = r + 1
    endloop
    set r = 4
    loop
        exitwhen r > 15
        set c = ModuloInteger(r - 4, 4)
        call Scene_Put(bs_model[r], (c - 1.5) * 260.0, 2220.0 - 220.0 * ((r - 4) / 4), 0.0, 0.5)
        set r = r + 1
    endloop
endfunction

function Scene_Stage takes nothing returns nothing
    if not bs_made then
        set bs_made = true
        call Scene_Make()
    endif
    call SetTimeOfDay(12.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
    if ip_stage == 2 or ip_stage == 4 then
        call SetCameraField(CAMERA_FIELD_ROTATION, 140.0, 0.0)
    else
        call SetCameraField(CAMERA_FIELD_ROTATION, 90.0, 0.0)
    endif
    if ip_stage > 2 then
        call SetCameraPosition(0.0, 2000.0)
    else
        call SetCameraPosition(0.0, 0.0)
    endif
    call IP_Row("stage " + I2S(ip_stage))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(25.0)
endfunction
