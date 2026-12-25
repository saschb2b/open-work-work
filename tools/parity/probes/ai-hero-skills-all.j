// Whether each of the 24 melee Heroes of a computer learns the skills that its script's SetHeroLevels callback answers
// with (#2139). They gain one level every 2 s, from 1 to 10. A row names the Hero's level, the points it has left and
// the ranks of the four skills in the order of ai-hero-skills-all.ai, the ultimate last.
// The Tinker learns by a list of AMAI's, which names the skills that Engineering Upgrade puts in the place of others:
// Pocket Factory, the upgrade, then ANs1, ANeg, ANs2, ANg2, ANeg and three times ANc3. Its rows, one a level, name the
// upgrade's rank and the ranks of each skill and its three replacements.
// ai-hero-skills.j has when and how often the callback is asked.
// Run with: python3 tools/oww.py parity ai-hero-skills-all --import Scripts/ai-hero-skills-all.ai=tools/parity/probes/ai-hero-skills-all.ai
// globals
//     unit array ha_unit
//     string array ha_name
//     integer array ha_skill
//     integer ha_count = 0
//     integer ha_level = 1
//     unit ha_tinker = null
// endglobals

function HA_Hero takes integer id, string name, integer a, integer b, integer c, integer d returns nothing
    local location at = GetStartLocationLoc(GetPlayerStartLocation(Player(1)))
    local integer row = ha_count / 6
    set ha_unit[ha_count] = CreateUnit(Player(1), id, GetLocationX(at) - 500.0 + 200.0 * (ha_count - row * 6), GetLocationY(at) - 300.0 + 200.0 * row, 270.0)
    set ha_name[ha_count] = name
    set ha_skill[ha_count * 4] = a
    set ha_skill[ha_count * 4 + 1] = b
    set ha_skill[ha_count * 4 + 2] = c
    set ha_skill[ha_count * 4 + 3] = d
    set ha_count = ha_count + 1
    call RemoveLocation(at)
endfunction

function HA_Row takes integer i returns nothing
    local unit u = ha_unit[i]
    local string s = ha_name[i] + " level " + I2S(GetHeroLevel(u)) + ", points " + I2S(GetHeroSkillPoints(u)) + ", ranks"
    set s = s + " " + I2S(GetUnitAbilityLevel(u, ha_skill[i * 4])) + " " + I2S(GetUnitAbilityLevel(u, ha_skill[i * 4 + 1]))
    set s = s + " " + I2S(GetUnitAbilityLevel(u, ha_skill[i * 4 + 2])) + " " + I2S(GetUnitAbilityLevel(u, ha_skill[i * 4 + 3]))
    call Preload("PROBE " + s)
endfunction

function HA_Four takes string name, integer a, integer b, integer c, integer d returns string
    local string s = ", " + name + " " + I2S(GetUnitAbilityLevel(ha_tinker, a)) + " " + I2S(GetUnitAbilityLevel(ha_tinker, b))
    return s + " " + I2S(GetUnitAbilityLevel(ha_tinker, c)) + " " + I2S(GetUnitAbilityLevel(ha_tinker, d))
endfunction

function HA_Tinker takes nothing returns nothing
    local string s = "Goblin Tinker level " + I2S(GetHeroLevel(ha_tinker)) + ", points " + I2S(GetHeroSkillPoints(ha_tinker))
    set s = s + ", upgrade " + I2S(GetUnitAbilityLevel(ha_tinker, 'ANeg')) + HA_Four("factory", 'ANsy', 'ANs1', 'ANs2', 'ANs3')
    call Preload("PROBE " + s + HA_Four("rockets", 'ANcs', 'ANc1', 'ANc2', 'ANc3') + HA_Four("robot", 'ANrg', 'ANg1', 'ANg2', 'ANg3'))
    if ha_level < 10 then
        call SetHeroLevel(ha_tinker, ha_level + 1, false)
    endif
endfunction

// Every 2 s: the Heroes at level 1, 6 and 10 get a row each, the others only the next level.
function HA_Step takes nothing returns nothing
    local integer i = 0
    call HA_Tinker()
    loop
        exitwhen i == ha_count
        if ha_level == 1 or ha_level == 6 or ha_level == 10 then
            call HA_Row(i)
        endif
        if ha_level < 10 then
            call SetHeroLevel(ha_unit[i], ha_level + 1, false)
        endif
        set i = i + 1
    endloop
    set ha_level = ha_level + 1
    if ha_level > 10 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-hero-skills-all.txt")
    endif
endfunction

// The Heroes come 2 s after the script, which has named its callback by then.
function HA_Begin takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call HA_Hero('Hpal', "Paladin", 'AHhb', 'AHds', 'AHad', 'AHre')
    call HA_Hero('Hamg', "Archmage", 'AHwe', 'AHab', 'AHbz', 'AHmt')
    call HA_Hero('Hmkg', "Mountain King", 'AHtb', 'AHtc', 'AHbh', 'AHav')
    call HA_Hero('Hblm', "Blood Mage", 'AHfs', 'AHbn', 'AHdr', 'AHpx')
    call HA_Hero('Obla', "Blademaster", 'AOwk', 'AOcr', 'AOmi', 'AOww')
    call HA_Hero('Ofar', "Far Seer", 'AOsf', 'AOcl', 'AOfs', 'AOeq')
    call HA_Hero('Otch', "Tauren Chieftain", 'AOsh', 'AOae', 'AOws', 'AOre')
    call HA_Hero('Oshd', "Shadow Hunter", 'AOhw', 'AOhx', 'AOsw', 'AOvd')
    call HA_Hero('Udea', "Death Knight", 'AUdc', 'AUau', 'AUdp', 'AUan')
    call HA_Hero('Ulic', "Lich", 'AUfn', 'AUfu', 'AUdr', 'AUdd')
    call HA_Hero('Udre', "Dreadlord", 'AUav', 'AUsl', 'AUcs', 'AUin')
    call HA_Hero('Ucrl', "Crypt Lord", 'AUim', 'AUcb', 'AUts', 'AUls')
    call HA_Hero('Ekee', "Keeper of the Grove", 'AEer', 'AEfn', 'AEah', 'AEtq')
    call HA_Hero('Emoo', "Priestess of the Moon", 'AEar', 'AHfa', 'AEst', 'AEsf')
    call HA_Hero('Edem', "Demon Hunter", 'AEmb', 'AEim', 'AEev', 'AEme')
    call HA_Hero('Ewar', "Warden", 'AEfk', 'AEbl', 'AEsh', 'AEsv')
    call HA_Hero('Nngs', "Naga Sea Witch", 'ANfl', 'ANfa', 'ANms', 'ANto')
    call HA_Hero('Nbrn', "Dark Ranger", 'ANba', 'ANsi', 'ANdr', 'ANch')
    call HA_Hero('Npbm', "Pandaren Brewmaster", 'ANbf', 'ANdh', 'ANdb', 'ANef')
    call HA_Hero('Nbst', "Beastmaster", 'ANsg', 'ANsq', 'ANsw', 'ANst')
    call HA_Hero('Nplh', "Pit Lord", 'ANrf', 'ANca', 'ANht', 'ANdo')
    call HA_Hero('Nalc', "Goblin Alchemist", 'ANhs', 'ANab', 'ANcr', 'ANtm')
    call HA_Hero('Nfir', "Firelord", 'ANlm', 'ANia', 'ANso', 'ANvc')
    set ha_tinker = CreateUnitAtLoc(Player(1), 'Ntin', GetStartLocationLoc(GetPlayerStartLocation(Player(1))), 270.0)
    call TimerStart(CreateTimer(), 2.0, true, function HA_Step)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call StartMeleeAI(Player(1), "Scripts\\ai-hero-skills-all.ai")
    call TimerStart(CreateTimer(), 2.0, false, function HA_Begin)
endfunction
