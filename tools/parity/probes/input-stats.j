// SCENE for input-probe.py (no input; the script only waits): the numbers behind the info panel. For Heroes at level 1
// and 5, a Footman, a Knight, a Peasant: agility, BlzGetUnitArmor, BlzGetUnitBaseDamage (index 0), max life, max mana,
// before and after the player has Plating (Rhar 1) and Steel Forged Swords (Rhme 1): retail's panel read armor 4 for a
// level 1 Paladin and ours 3 (input-hud.j stage 7).
// globals
//     integer st_n = 0
// endglobals

function ST_One takes integer id, integer level, string name returns nothing
    local unit u = CreateUnit(Player(0), id, 0.0, I2R(st_n) * 200.0, 270.0)
    set st_n = st_n + 1
    if level > 1 then
        call SetHeroLevel(u, level, false)
    endif
    call IP_Row(name + " L" + I2S(level) + " agi=" + I2S(GetHeroAgi(u, false)) + " armor=" + R2SW(BlzGetUnitArmor(u), 1, 3) + " dmg=" + I2S(BlzGetUnitBaseDamage(u, 0)) + " life=" + R2SW(GetUnitState(u, UNIT_STATE_MAX_LIFE), 1, 1) + " mana=" + R2SW(GetUnitState(u, UNIT_STATE_MAX_MANA), 1, 1))
    call RemoveUnit(u)
endfunction

function ST_All takes string tag returns nothing
    call ST_One('Hpal', 1, "Paladin" + tag)
    call ST_One('Hpal', 5, "Paladin" + tag)
    call ST_One('Hamg', 1, "Archmage" + tag)
    call ST_One('Hmkg', 1, "MountainKing" + tag)
    call ST_One('Hblm', 1, "BloodMage" + tag)
    call ST_One('Ofar', 1, "FarSeer" + tag)
    call ST_One('Udea', 1, "DeathKnight" + tag)
    call ST_One('Ekee', 1, "Keeper" + tag)
    call ST_One('hfoo', 1, "Footman" + tag)
    call ST_One('hkni', 1, "Knight" + tag)
    call ST_One('hpea', 1, "Peasant" + tag)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Begin(60.0)
    call ST_All("")
    call SetPlayerTechResearched(Player(0), 'Rhar', 1)
    call SetPlayerTechResearched(Player(0), 'Rhme', 1)
    call ST_All("+Rhar1Rhme1")
endfunction
