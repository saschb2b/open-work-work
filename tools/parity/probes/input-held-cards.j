// SCENE for input-probe.py (#2139): the command cards of units that are held where they are, by day: which buttons go
// dark. The hold comes 0.3 s into a stage, the shot 2 s in (input-held-cards.txt), and at 2.8 s a script gives the unit
// the order in brackets. The Peasant's card is in input-held-clicks.j too.
//   net     s1 Ghoul (cannibalize)  s2 Acolyte  s3 Wisp  s4 Peon  s5 Crypt Fiend (burrow)  s6 Footman (defend)
//           s7 Druid of the Claw (bearform)  s8 Warden (blink 400 away)  s9 Goblin Shredder  s10 Blademaster (windwalk)
//           s11 Archer  s12 Druid of the Talon (ravenform)  s13 Spirit Walker (uncorporealform)
//           s14 Demon Hunter (metamorphosis)  s15 Tinker (robogoblin)  s16 Alchemist (chemicalrage)
//           s17 Gargoyle (stoneform)  s18 Naga Myrmidon (submerge)  s19 Mountain King (avatar)  s20 Peasant (militia)
//   roots   s21 Acolyte  s22 Crypt Fiend (burrow)  s23 Warden (blink)  s24 Druid of the Claw (bearform)
//   Purge   s25 Acolyte  s26 Warden (blink)  s27 Druid of the Claw (bearform)
// Rows: "TOLD <stage>" with the order's answer and the unit's order after it, "held" while the hold is on it, and "END"
// at 3.7 s with the unit's order and how far east it stands, in tens.
// globals
//     unit hc_unit = null
//     unit hc_cast = null
//     string hc_hold = ""
//     integer array hc_type
//     integer array hc_skill
//     string array hc_order
//     integer hc_n = 0
// endglobals

function Hc_Add takes integer id, integer skill, string order returns nothing
    set hc_n = hc_n + 1
    set hc_type[hc_n] = id
    set hc_skill[hc_n] = skill
    set hc_order[hc_n] = order
endfunction

function Hc_Now takes nothing returns string
    local string s = I2S(GetUnitCurrentOrder(hc_unit)) + ", " + I2S(R2I((GetUnitX(hc_unit) - GetStartLocationX(0)) / 10.0))
    if GetUnitAbilityLevel(hc_unit, 'Beng') > 0 or GetUnitAbilityLevel(hc_unit, 'Bena') > 0 or GetUnitAbilityLevel(hc_unit, 'BEer') > 0 or GetUnitAbilityLevel(hc_unit, 'Bprg') > 0 then
        return s + ", held"
    endif
    return s
endfunction

function Hc_End takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call IP_Row("END " + I2S(ip_stage) + " " + Hc_Now())
endfunction

function Hc_Tell takes nothing returns nothing
    local string order = hc_order[ip_stage]
    local boolean taken
    call DestroyTimer(GetExpiredTimer())
    if order == "" then
        call IP_Row("NOW " + I2S(ip_stage) + " " + GetUnitName(hc_unit) + " " + Hc_Now())
        return
    endif
    if order == "blink" then
        set taken = IssuePointOrder(hc_unit, order, GetStartLocationX(0) + 400.0, GetStartLocationY(0))
    else
        set taken = IssueImmediateOrder(hc_unit, order)
    endif
    if taken then
        call IP_Row("TOLD " + I2S(ip_stage) + " " + GetUnitName(hc_unit) + " " + order + " true " + Hc_Now())
    else
        call IP_Row("TOLD " + I2S(ip_stage) + " " + GetUnitName(hc_unit) + " " + order + " false " + Hc_Now())
    endif
endfunction

function Hc_Cast takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call PauseUnit(hc_cast, false)
    if not IssueTargetOrder(hc_cast, hc_hold, hc_unit) then
        call IP_Row(hc_hold + " refused")
    endif
endfunction

function Hc_Gone takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call ShowUnit(hc_cast, false)
endfunction

function Hc_Holder takes integer id, integer skill, string order returns nothing
    set hc_hold = order
    set hc_cast = IP_Make(Player(1), id, GetStartLocationX(0) - 250.0, GetStartLocationY(0), "caster")
    call SelectHeroSkill(hc_cast, skill)
    call SetUnitState(hc_cast, UNIT_STATE_MANA, 500.0)
    call SetUnitInvulnerable(hc_cast, true)
    call PauseUnit(hc_cast, true)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer s = ip_stage
    set hc_unit = IP_Make(Player(0), hc_type[s], GetStartLocationX(0), GetStartLocationY(0), "unit")
    if hc_skill[s] != 0 then
        call SetHeroLevel(hc_unit, 6, false)
        call SelectHeroSkill(hc_unit, hc_skill[s])
    endif
    call SetUnitState(hc_unit, UNIT_STATE_MANA, 500.0)
    call SelectUnit(hc_unit, true)
    if s <= 20 then
        call Hc_Holder('orai', 'Aens', "ensnare")
    elseif s <= 24 then
        call Hc_Holder('Ekee', 'AEer', "entanglingroots")
    else
        call Hc_Holder('oshm', 'Apg2', "purge")
    endif
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call TimerStart(CreateTimer(), 0.3, false, function Hc_Cast)
    call TimerStart(CreateTimer(), 1.2, false, function Hc_Gone)
    call TimerStart(CreateTimer(), 2.8, false, function Hc_Tell)
    call TimerStart(CreateTimer(), 3.7, false, function Hc_End)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    call SetPlayerTechResearched(Player(0), 'Ruac', 1)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Ruwb', 1)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rnsb', 1)
    call Hc_Add('ugho', 0, "cannibalize")
    call Hc_Add('uaco', 0, "")
    call Hc_Add('ewsp', 0, "")
    call Hc_Add('opeo', 0, "")
    call Hc_Add('ucry', 0, "burrow")
    call Hc_Add('hfoo', 0, "defend")
    call Hc_Add('edoc', 0, "bearform")
    call Hc_Add('Ewar', 'AEbl', "blink")
    call Hc_Add('ngir', 0, "")
    call Hc_Add('Obla', 'AOwk', "windwalk")
    call Hc_Add('earc', 0, "")
    call Hc_Add('edot', 0, "ravenform")
    call Hc_Add('ospw', 0, "uncorporealform")
    call Hc_Add('Edem', 'AEme', "metamorphosis")
    call Hc_Add('Ntin', 'ANrg', "robogoblin")
    call Hc_Add('Nalc', 'ANcr', "chemicalrage")
    call Hc_Add('ugar', 0, "stoneform")
    call Hc_Add('nmyr', 0, "submerge")
    call Hc_Add('Hmkg', 'AHav', "avatar")
    call Hc_Add('hpea', 0, "militia")
    call Hc_Add('uaco', 0, "")
    call Hc_Add('ucry', 0, "burrow")
    call Hc_Add('Ewar', 'AEbl', "blink")
    call Hc_Add('edoc', 0, "bearform")
    call Hc_Add('uaco', 0, "")
    call Hc_Add('Ewar', 'AEbl', "blink")
    call Hc_Add('edoc', 0, "bearform")
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(200.0)
endfunction
