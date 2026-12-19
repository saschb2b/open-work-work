// SCENE for input-probe.py on things.w3x of map-fog.py (#3131): what fades into the distance fog. Each place is seen
// without fog, half in green fog, wholly in green fog and wholly in black fog:
//   s1 to s4    a selected Paladin, Wisp, Dragonhawk Rider, Abomination, Farm and Shade; building fire, rain, Divine
//               Shield, Breath of Fire, Unholy Aura and Blizzard; two lightnings and a fireball
//   s5 to s8    building fire of every filter mode (blend, additive, modulate, modulate 2x, alpha key), the nearer row
//               marked Unfogged; three images, Thunder Clap's cracks, a dead Murloc and a dead Footman
//   s9 to s12   the Shade with ribbons: alpha key, the same Unfogged, blend, the same Unfogged, additive, modulate
//   s13 to s16  weather: dungeon fog, rain, snow, rays of light (the one row without useFog) and wind
//
// globals
//     boolean ft_made = false
// endglobals
function FT_Image takes real x, real y, integer kind returns nothing
    local image i = CreateImage("ReplaceableTextures\\Selection\\SelectionCircleLarge.blp", 200.0, 200.0, 0.0, x - 100.0, y - 100.0, 0.0, 0.0, 0.0, 0.0, kind)
    call SetImageRenderAlways(i, true)
    call ShowImage(i, true)
    set i = null
endfunction

function FT_Weather takes real x, integer kind returns nothing
    local rect r = Rect(x - 200.0, 2200.0, x + 200.0, 2800.0)
    call EnableWeatherEffect(AddWeatherEffect(r, kind), true)
    set r = null
endfunction

function FT_Things takes nothing returns nothing
    call SelectUnit(IP_Make(Player(0), 'Hpal', -700.0, 300.0, "paladin"), true)
    call IP_Make(Player(0), 'ewsp', -450.0, 300.0, "wisp")
    call IP_Make(Player(0), 'hdhw', -200.0, 300.0, "hawk")
    call IP_Make(Player(0), 'uabo', 50.0, 300.0, "abomination")
    call IP_Make(Player(0), 'hhou', 350.0, 300.0, "farm")
    call IP_Make(Player(0), 'ushd', 650.0, 300.0, "shade")
    call AddSpecialEffect("Environment\\LargeBuildingFire\\LargeBuildingFire1.mdl", -700.0, -100.0)
    call AddSpecialEffect("Abilities\\Spells\\Other\\Monsoon\\MonsoonRain.mdl", -450.0, -100.0)
    call AddSpecialEffect("Abilities\\Spells\\Human\\DivineShield\\DivineShieldTarget.mdl", -200.0, -100.0)
    call AddSpecialEffect("Abilities\\Spells\\Other\\BreathOfFire\\BreathOfFireTarget.mdl", 50.0, -100.0)
    call AddSpecialEffect("Abilities\\Spells\\Undead\\UnholyAura\\UnholyAura.mdl", 350.0, -100.0)
    call AddSpecialEffect("Abilities\\Spells\\Human\\Blizzard\\BlizzardTarget.mdl", 650.0, -100.0)
    call AddLightning("CLPB", false, -800.0, -400.0, -200.0, -400.0)
    call AddLightning("DRAL", false, -100.0, -400.0, 400.0, -400.0)
    call AddSpecialEffect("Abilities\\Weapons\\FireBallMissile\\FireBallMissile.mdl", 650.0, -400.0)
endfunction

function FT_Parts takes real y returns nothing
    local integer n = 0
    loop
        exitwhen n == 5
        call AddSpecialEffect("fog" + I2S(n) + "_0.mdx", (n - 2) * 280.0, y + 350.0)
        call AddSpecialEffect("fog" + I2S(n) + "_1.mdx", (n - 2) * 280.0, y + 50.0)
        set n = n + 1
    endloop
    call FT_Image(-600.0, y - 300.0, 1)
    call FT_Image(-350.0, y - 300.0, 2)
    call FT_Image(-100.0, y - 300.0, 4)
endfunction

function FT_Ribbons takes real x returns nothing
    call AddSpecialEffect("ribbon1_0.mdx", x - 550.0, 100.0)
    call AddSpecialEffect("ribbon1_1.mdx", x - 330.0, 100.0)
    call AddSpecialEffect("ribbon2_0.mdx", x - 110.0, 100.0)
    call AddSpecialEffect("ribbon2_1.mdx", x + 110.0, 100.0)
    call AddSpecialEffect("ribbon3_0.mdx", x + 330.0, 100.0)
    call AddSpecialEffect("ribbon5_0.mdx", x + 550.0, 100.0)
endfunction

function FT_Make takes nothing returns nothing
    if ft_made then
        return
    endif
    set ft_made = true
    call FT_Things()
    call FT_Parts(-2500.0)
    call FT_Ribbons(2600.0)
    call FT_Weather(-900.0, 'FDgh')
    call FT_Weather(-450.0, 'RLhr')
    call FT_Weather(0.0, 'SNhs')
    call FT_Weather(450.0, 'LRaa')
    call FT_Weather(900.0, 'WNcw')
endfunction

function FT_Marks takes nothing returns nothing
    local ubersplat s = CreateUbersplat(250.0, -2800.0, "THND", 255, 255, 255, 255, false, false)
    call SetUbersplatRenderAlways(s, true)
    call ShowUbersplat(s, true)
    call KillUnit(IP_Make(Player(0), 'nmrl', 600.0, -2800.0, "murloc"))
    call KillUnit(IP_Make(Player(0), 'hfoo', 800.0, -2800.0, "footman"))
    set s = null
endfunction

function Scene_Stage takes nothing returns nothing
    local integer place = (ip_stage - 1) / 4
    local integer fog = ip_stage - 1 - place * 4
    local real x = 0.0
    local real y = 0.0
    call FT_Make()
    if fog == 0 then
        call SetTerrainFogEx(0, 90000.0, 100000.0, 0.0, 0.0, 0.0, 0.0)
    elseif fog == 1 then
        call SetTerrainFogEx(0, 1000.0, 3000.0, 0.5, 0.0, 1.0, 0.0)
    elseif fog == 2 then
        call SetTerrainFogEx(0, 500.0, 1000.0, 0.5, 0.0, 1.0, 0.0)
    else
        call SetTerrainFogEx(0, 500.0, 1000.0, 0.5, 0.0, 0.0, 0.0)
    endif
    if place == 1 then
        set y = -2500.0
        call FT_Marks()
    elseif place == 2 then
        set x = 2600.0
    elseif place == 3 then
        set y = 2500.0
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 300.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2000.0, 0.0)
    call SetCameraPosition(x, y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    call SuspendTimeOfDay(true)
    call SetTimeOfDay(12.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(90.0)
endfunction
