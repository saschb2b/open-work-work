// Whether a computer's hero learns the skill that its script's SetHeroLevels callback answers with (#2139). The computer is
// Player(1). A row names the hero's level, the points it has left, the rank of its skills, and how often the callback was
// asked and for which level last.
//   trained   an Archmage from the computer's own Altar of Kings, whose level is then set to 2
//   made      a Paladin made by the map, whose level is then set to 2, 3 and 6
//   itself    a Mountain King, whose callback also calls SelectHeroSkill itself, as AMAI's does
// Run with: python3 tools/oww.py parity ai-hero-skills --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-hero-skills.ai=tools/parity/probes/ai-hero-skills.ai
// globals
//     integer hs_step = 0
//     integer hs_wait = 0
//     unit hs_hero = null
//     unit hs_altar = null
// endglobals

function HS_Row takes string name, integer first, integer second, integer third returns nothing
    local integer told = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = name + " level " + I2S(GetHeroLevel(hs_hero)) + ", points " + I2S(GetHeroSkillPoints(hs_hero)) + ", ranks"
    set s = s + " " + I2S(GetUnitAbilityLevel(hs_hero, first)) + " " + I2S(GetUnitAbilityLevel(hs_hero, second))
    set s = s + " " + I2S(GetUnitAbilityLevel(hs_hero, third))
    call Preload("PROBE " + s + ", asked " + I2S(told / 100) + ", last for level " + I2S(told - told / 100 * 100))
endfunction

function HS_Make takes integer id returns nothing
    if hs_hero != null then
        call RemoveUnit(hs_hero)
    endif
    set hs_hero = CreateUnit(Player(1), id, 3300.0, 4300.0, 270.0)
endfunction

// The Archmage, once the Altar has trained him.
function HS_Trained takes nothing returns boolean
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(1), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null or GetUnitTypeId(u) == 'Hamg'
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    set hs_hero = u
    return u != null
endfunction

// Every 2 s; the Altar takes 55 s.
function HS_Step takes nothing returns nothing
    if hs_step == 2 and hs_wait < 40 and not HS_Trained() then
        set hs_wait = hs_wait + 1
        return
    endif
    set hs_step = hs_step + 1
    if hs_step == 1 then
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    elseif hs_step == 2 then
        if IssueImmediateOrderById(hs_altar, 'Hamg') then
            call Preload("PROBE the Altar trains")
        endif
    elseif hs_step == 4 then
        call HS_Row("trained", 'AHbz', 'AHwe', 'AHab')
        call SetHeroLevel(hs_hero, 2, false)
    elseif hs_step == 5 then
        call HS_Row("trained", 'AHbz', 'AHwe', 'AHab')
        call HS_Make('Hpal')
    elseif hs_step == 6 then
        call HS_Row("made", 'AHhb', 'AHds', 'AHre')
        call SetHeroLevel(hs_hero, 2, false)
    elseif hs_step == 7 then
        call HS_Row("made", 'AHhb', 'AHds', 'AHre')
        call SetHeroLevel(hs_hero, 3, false)
    elseif hs_step == 8 then
        call HS_Row("made", 'AHhb', 'AHds', 'AHre')
        call SetHeroLevel(hs_hero, 6, false)
    elseif hs_step == 9 then
        call HS_Row("made", 'AHhb', 'AHds', 'AHre')
        call HS_Make('Hmkg')
    elseif hs_step == 10 then
        call HS_Row("itself", 'AHtb', 'AHtc', 'AHbh')
        call SetHeroLevel(hs_hero, 2, false)
    elseif hs_step == 11 then
        call HS_Row("itself", 'AHtb', 'AHtc', 'AHbh')
        call SetHeroLevel(hs_hero, 3, false)
    elseif hs_step == 12 then
        call HS_Row("itself", 'AHtb', 'AHtc', 'AHbh')
        call SetHeroLevel(hs_hero, 6, false)
    elseif hs_step == 13 then
        call HS_Row("itself", 'AHtb', 'AHtc', 'AHbh')
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-hero-skills.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call CreateUnit(Player(1), 'htow', 3776.0, 4928.0, 270.0)
    set hs_altar = CreateUnit(Player(1), 'halt', 2944.0, 4032.0, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-hero-skills.ai")
    call TimerStart(CreateTimer(), 2.0, true, function HS_Step)
endfunction
