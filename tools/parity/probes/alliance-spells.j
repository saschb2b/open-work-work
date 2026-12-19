// #2931: which units spells, splash and autocast take by the side words of their target list (alliance-words.j found the
// alliance flags that decide). Lost Temple's creeps are removed first. The owner of the target is an enemy, a player
// Player 0 is only passive to, one it also shares spells with (an ally), Neutral Passive and Player 0 itself.
// "PROBE hit" rows, 4 s each: casters of Player 0 around the owner's Footman, which stands beside an enemy Footman. Each
// source that hurt it, with its first damage, and the buffs it got. The single targets are the enemy's.
// "PROBE wave" rows, 4 s each: the same with Silence, Starfall and Impale, for a Sorceress, who can be silenced.
// "PROBE harm" and "PROBE more" rows: whether single hostile orders at the owner's Footman, or Sorceress for mana, are
// taken, and a Scroll of Town Portal at the owner's Town Hall.
// "PROBE help" rows, 5 s each: whether single orders at the owner's wounded Footman (or Ghoul) are taken, what the
// Scroll of Healing and Tranquility gave it, the other buffs, whom idle casters with autocast took, and whether
// Resurrection was taken beside the owner's corpse.
// globals
//     integer as_state = 0
//     string as_kind = ""
//     string as_name = ""
//     string as_row = ""
//     string as_seen = ""
//     real as_life = 0.0
//     player as_owner = null
//     unit as_aim = null
//     unit as_ghoul = null
//     unit as_mage = null
//     unit as_decoy = null
//     unit as_hall = null
//     unit as_healer = null
//     group as_all = null
//     trigger as_trigger = null
// endglobals

function AS_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function AS_Unit takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, x, y, 0.0)
    call GroupAddUnit(as_all, u)
    call UnitRemoveAbility(u, 'Aatk')
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    return u
endfunction

function AS_Hero takes integer id, integer spell, real x, real y returns unit
    local unit u = AS_Unit(Player(0), id, x, y)
    call SetHeroLevel(u, 6, false)
    call SelectHeroSkill(u, spell)
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    return u
endfunction

function AS_Hit takes nothing returns nothing
    local string name = GetUnitName(GetEventDamageSource())
    local integer i = 0
    call SetWidgetLife(GetTriggerUnit(), 420.0)
    if GetTriggerUnit() == as_decoy then
        return
    endif
    loop
        exitwhen i + StringLength(name) > StringLength(as_seen)
        if SubString(as_seen, i, i + StringLength(name)) == name then
            return
        endif
        set i = i + 1
    endloop
    set as_seen = as_seen + " " + name + " " + R2SW(GetEventDamage(), 1, 0)
endfunction

function AS_Buff takes string name, integer buff returns nothing
    if GetUnitAbilityLevel(as_aim, buff) > 0 then
        set as_row = as_row + " " + name
    endif
endfunction

function AS_HitLate takes nothing returns nothing
    call AS_Buff("Silence", 'BNsi')
    call AS_Buff("DrunkenHaze", 'BNdh')
    call AS_Buff("Howl", 'BNht')
    call AS_Buff("SlowPoison", 'Bspo')
    call AS_Buff("Stunned", 'BPSE')
    call Preload("PROBE " + as_kind + " " + as_name + as_seen + " |" + as_row)
    call DestroyTimer(GetExpiredTimer())
endfunction

function AS_HitNow takes nothing returns nothing
    local real x = GetUnitX(as_aim)
    local real y = GetUnitY(as_aim)
    local unit u
    set as_row = ""
    call IssuePointOrder(AS_Hero('Udre', 'AUcs', x - 350.0, y), "carrionswarm", x, y)
    call IssuePointOrder(AS_Hero('Otch', 'AOsh', x - 350.0, y + 130.0), "shockwave", x, y)
    call IssuePointOrder(AS_Hero('Npbm', 'ANbf', x - 350.0, y - 130.0), "breathoffire", x, y)
    call IssuePointOrder(AS_Hero('Ntin', 'ANcs', x - 250.0, y + 280.0), "clusterrockets", x, y)
    call IssuePointOrder(AS_Hero('Udea', 'AUdd', x + 50.0, y + 350.0), "deathanddecay", x, y)
    call IssuePointOrder(AS_Hero('Hamg', 'AHbz', x + 200.0, y + 300.0), "blizzard", x, y)
    set as_row = as_row + AS_Bool(IssuePointOrder(AS_Hero('Nbrn', 'ANsi', x - 250.0, y - 280.0), "silence", x, y))
    call IssueTargetOrder(AS_Hero('Ulic', 'AUfn', x - 100.0, y - 350.0), "frostnova", as_decoy)
    call IssueTargetOrder(AS_Hero('Ofar', 'AOcl', x + 50.0, y - 350.0), "chainlightning", as_decoy)
    set as_row = as_row + AS_Bool(IssueTargetOrder(AS_Hero('Npbm', 'ANdh', x + 200.0, y - 300.0), "drunkenhaze", as_decoy))
    call IssueImmediateOrder(AS_Hero('Edem', 'AEim', x + 100.0, y + 120.0), "immolation")
    set as_row = as_row + AS_Bool(IssueImmediateOrder(AS_Hero('Nplh', 'ANht', x + 300.0, y + 150.0), "howlofterror"))
    set u = CreateUnit(Player(0), 'hmtm', x + 600.0, y, 180.0)
    call GroupAddUnit(as_all, u)
    call IssueTargetOrder(u, "attack", as_decoy)
    set u = CreateUnit(Player(0), 'Nplh', x + 170.0, y - 20.0, 180.0)
    call GroupAddUnit(as_all, u)
    call SelectHeroSkill(u, 'ANca')
    call SetHeroLevel(u, 5, false)
    call SelectHeroSkill(u, 'ANca')
    call SelectHeroSkill(u, 'ANca')
    call IssueTargetOrder(u, "attack", as_decoy)
    call TimerStart(GetExpiredTimer(), 3.2, false, function AS_HitLate)
    set u = null
endfunction

// Impale comes a second late, because a thrown Sorceress cannot be silenced.
function AS_WaveLate takes nothing returns nothing
    local real x = GetUnitX(as_aim)
    local real y = GetUnitY(as_aim)
    call AS_Buff("Silence", 'BNsi')
    set as_row = as_row + " then"
    call IssuePointOrder(AS_Hero('Ucrl', 'AUim', x - 350.0, y), "impale", x, y)
    call TimerStart(GetExpiredTimer(), 2.8, false, function AS_HitLate)
endfunction

function AS_WaveNow takes nothing returns nothing
    local real x = GetUnitX(as_aim)
    local real y = GetUnitY(as_aim)
    set as_row = ""
    call IssuePointOrder(AS_Hero('Nbrn', 'ANsi', x - 250.0, y - 280.0), "silence", x, y)
    call IssueImmediateOrder(AS_Hero('Emoo', 'AEsf', x - 100.0, y + 300.0), "starfall")
    call TimerStart(GetExpiredTimer(), 1.2, false, function AS_WaveLate)
endfunction

// Whether a caster that is gone at once takes the order.
function AS_Order takes string name, integer id, integer spell, string order, unit target returns nothing
    local unit u = AS_Unit(Player(0), id, GetUnitX(target) - 400.0, GetUnitY(target))
    if IsUnitType(u, UNIT_TYPE_HERO) then
        call SetHeroLevel(u, 6, false)
        call SelectHeroSkill(u, spell)
        call SetUnitState(u, UNIT_STATE_LIFE, 200.0)
    else
        call UnitAddAbility(u, spell)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 400.0)
    set as_row = as_row + " " + name + "=" + AS_Bool(IssueTargetOrder(u, order, target))
    call RemoveUnit(u)
    set u = null
endfunction

function AS_Cast takes nothing returns nothing
    set as_seen = as_seen + " " + GetUnitName(GetTriggerUnit()) + ">" + GetUnitName(GetSpellTargetUnit())
endfunction

function AS_HelpLate takes nothing returns nothing
    local unit u = AS_Hero('Hpal', 'AHre', GetUnitX(as_aim) + 200.0, GetUnitY(as_aim))
    set as_row = as_row + " | Tranquility " + R2SW(GetWidgetLife(as_aim) - as_life, 1, 0)
    call AS_Buff("Voodoo", 'BOvd')
    call AS_Buff("Roar", 'Broa')
    call Preload("PROBE help " + as_name + as_row + " | Resurrection=" + AS_Bool(IssueImmediateOrder(u, "resurrection")) + " | cast" + as_seen)
    call DestroyTimer(GetExpiredTimer())
    set u = null
endfunction

function AS_HelpMid takes nothing returns nothing
    local real x = GetUnitX(as_aim)
    local real y = GetUnitY(as_aim)
    set as_row = as_row + " | Scroll " + R2SW(GetWidgetLife(as_aim) - as_life, 1, 0)
    set as_life = GetWidgetLife(as_aim)
    call IssueImmediateOrder(AS_Hero('Ekee', 'AEtq', x - 200.0, y + 200.0), "tranquility")
    call IssueImmediateOrder(AS_Hero('Oshd', 'AOvd', x - 200.0, y - 200.0), "voodoo")
    call IssueImmediateOrder(AS_Unit(Player(0), 'edcm', x, y - 250.0), "roar")
    call TimerStart(GetExpiredTimer(), 2.0, false, function AS_HelpLate)
endfunction

function AS_HelpNow takes nothing returns nothing
    local real x = GetUnitX(as_aim)
    local real y = GetUnitY(as_aim)
    local unit u
    local item scroll
    local string helps
    set as_row = ""
    call AS_Order("Bloodlust", 'oshm', 'Ablo', "bloodlust", as_aim)
    call AS_Order("Rejuvenation", 'edoc', 'Arej', "rejuvination", as_aim)
    call AS_Order("Heal", 'hmpr', 'Ahea', "heal", as_aim)
    call AS_Order("Invisibility", 'hsor', 'Aivs', "invisibility", as_aim)
    call AS_Order("FrostArmor", 'Ulic', 'AUfu', "frostarmor", as_aim)
    call AS_Order("AntiMagicShell", 'hsor', 'Aams', "antimagicshell", as_aim)
    call AS_Order("UnholyFrenzy", 'unec', 'Auhf', "unholyfrenzy", as_aim)
    call AS_Order("SpiritLink", 'ospw', 'Aspl', "spiritlink", as_aim)
    call AS_Order("DeathCoil", 'Udea', 'AUdc', "deathcoil", as_aim)
    call AS_Order("CoilGhoul", 'Udea', 'AUdc', "deathcoil", as_ghoul)
    call AS_Order("HolyLight", 'Hpal', 'AHhb', "holybolt", as_aim)
    call AS_Order("HolyGhoul", 'Hpal', 'AHhb', "holybolt", as_ghoul)
    call AS_Order("Charm", 'Nbrn', 'ANch', "charm", as_aim)
    call AS_Order("Polymorph", 'hsor', 'Aply', "polymorph", as_aim)
    call AS_Order("Repair", 'hpea', 'Ahrp', "repair", as_decoy)
    set helps = as_row
    set as_row = ""
    call AS_Order("ChainLightning", 'Ofar', 'AOcl', "chainlightning", as_aim)
    call AS_Order("ForkedLightning", 'Hvsh', 'ANfl', "forkedlightning", as_aim)
    call AS_Order("FrostNova", 'Ulic', 'AUfn', "frostnova", as_aim)
    call AS_Order("ShadowStrike", 'Ewar', 'AEsh', "shadowstrike", as_aim)
    call AS_Order("AcidBomb", 'Nalc', 'ANab', "acidbomb", as_aim)
    call AS_Order("Transmute", 'Nalc', 'ANtm', "transmute", as_aim)
    call AS_Order("SoulBurn", 'Nfir', 'ANso', "soulburn", as_aim)
    call AS_Order("Doom", 'Nplh', 'ANdo', "doom", as_aim)
    call AS_Order("LifeDrain", 'Nbrn', 'ANdr', "drain", as_aim)
    call AS_Order("Hex", 'Oshd', 'AOhx', "hex", as_aim)
    call AS_Order("Sleep", 'Udre', 'AUsl', "sleep", as_aim)
    call AS_Order("Impale", 'Ucrl', 'AUim', "impale", as_aim)
    call AS_Order("Roots", 'Ekee', 'AEer', "entanglingroots", as_aim)
    call AS_Order("Banish", 'Hblm', 'AHbn', "banish", as_aim)
    call Preload("PROBE harm " + as_name + as_row)
    set as_row = ""
    call AS_Order("Purge", 'oshm', 'Apg2', "purge", as_aim)
    call AS_Order("FaerieFire", 'edot', 'Afae', "faeriefire", as_aim)
    call AS_Order("Cripple", 'unec', 'Acri', "cripple", as_aim)
    call AS_Order("Curse", 'uban', 'Acrs', "curse", as_aim)
    call AS_Order("Possession", 'uban', 'Apos', "possession", as_aim)
    call AS_Order("Ensnare", 'orai', 'Aens', "ensnare", as_aim)
    call AS_Order("Devour", 'okod', 'Adev', "devour", as_aim)
    call AS_Order("ManaBurn", 'Edem', 'AEmb', "manaburn", as_mage)
    call AS_Order("SiphonMana", 'Hblm', 'AHdr', "drain", as_mage)
    set u = AS_Unit(Player(0), 'Hmkg', x - 300.0, y + 350.0)
    set scroll = CreateItem('stwp', x, y)
    call UnitAddItem(u, scroll)
    set as_row = as_row + " TownPortal=" + AS_Bool(UnitUseItemTarget(u, scroll, as_hall))
    call RemoveUnit(u)
    call Preload("PROBE more " + as_name + as_row)
    set as_row = helps
    set as_healer = AS_Unit(Player(0), 'hmpr', x + 250.0, y + 100.0)
    call IssueImmediateOrder(as_healer, "healon")
    set u = AS_Unit(Player(0), 'hsor', x + 250.0, y - 100.0)
    call IssueImmediateOrder(u, "slowon")
    set as_life = GetWidgetLife(as_aim)
    set u = AS_Unit(Player(0), 'Hmkg', x - 100.0, y + 250.0)
    set scroll = CreateItem('shea', x, y)
    call UnitAddItem(u, scroll)
    call UnitUseItem(u, scroll)
    call TimerStart(GetExpiredTimer(), 0.1, false, function AS_HelpMid)
    set u = null
    set scroll = null
endfunction

function AS_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AS_Allow takes player owner, boolean passive, boolean spells returns nothing
    call SetPlayerAlliance(Player(0), owner, ALLIANCE_PASSIVE, passive)
    call SetPlayerAlliance(owner, Player(0), ALLIANCE_PASSIVE, passive)
    call SetPlayerAlliance(Player(0), owner, ALLIANCE_SHARED_SPELLS, spells)
    call SetPlayerAlliance(owner, Player(0), ALLIANCE_SHARED_SPELLS, spells)
endfunction

function AS_State takes string name, player owner, string kind returns nothing
    call ForGroup(as_all, function AS_Clear)
    call GroupClear(as_all)
    set as_owner = owner
    set as_name = name
    set as_kind = kind
    set as_seen = ""
    if as_trigger != null then
        call DestroyTrigger(as_trigger)
    endif
    set as_trigger = CreateTrigger()
    if kind == "wave" then
        set as_aim = AS_Unit(owner, 'hsor', -2200.0, -2700.0)
    else
        set as_aim = AS_Unit(owner, 'hfoo', -2200.0, -2700.0)
    endif
    if kind == "help" then
        call SetWidgetLife(as_aim, 100.0)
        set as_ghoul = AS_Unit(owner, 'ugho', -2200.0, -2850.0)
        call SetWidgetLife(as_ghoul, 100.0)
        set as_mage = AS_Unit(owner, 'hsor', -2300.0, -2900.0)
        set as_decoy = AS_Unit(owner, 'hhou', -2200.0, -2300.0)
        call SetWidgetLife(as_decoy, 200.0)
        set as_hall = AS_Unit(owner, 'htow', -3000.0, -2700.0)
        call KillUnit(AS_Unit(owner, 'hfoo', -2100.0, -2800.0))
        call TriggerRegisterPlayerUnitEvent(as_trigger, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
        call TriggerAddAction(as_trigger, function AS_Cast)
        call TimerStart(CreateTimer(), 1.5, false, function AS_HelpNow)
    else
        set as_decoy = AS_Unit(Player(3), 'hfoo', -2130.0, -2700.0)
        call TriggerRegisterUnitEvent(as_trigger, as_aim, EVENT_UNIT_DAMAGED)
        call TriggerRegisterUnitEvent(as_trigger, as_decoy, EVENT_UNIT_DAMAGED)
        call TriggerAddAction(as_trigger, function AS_Hit)
        if kind == "wave" then
            call TimerStart(CreateTimer(), 0.3, false, function AS_WaveNow)
        else
            call TimerStart(CreateTimer(), 0.3, false, function AS_HitNow)
        endif
    endif
endfunction

function AS_Next takes nothing returns nothing
    local integer n = as_state
    local string kind = "hit"
    set as_state = n + 1
    if n > 9 then
        set kind = "help"
        set n = n - 10
    elseif n > 4 then
        set kind = "wave"
        set n = n - 5
    endif
    if n == 0 then
        call AS_Allow(Player(1), false, false)
        call AS_State("enemy", Player(1), kind)
    elseif n == 1 then
        call AS_Allow(Player(1), true, false)
        call AS_State("passive", Player(1), kind)
    elseif n == 2 then
        call AS_Allow(Player(1), true, true)
        call AS_State("ally", Player(1), kind)
    elseif n == 3 then
        call AS_State("neutral", Player(PLAYER_NEUTRAL_PASSIVE), kind)
    elseif n == 4 then
        call AS_State("own", Player(0), kind)
    else
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("alliance-spells.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    set as_all = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerTechResearched(Player(0), 'Reeb', 1)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Roen', 1)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call SetPlayerTechResearched(Player(0), 'Rost', 2)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call SetPlayerTechResearched(Player(0), 'Rune', 2)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function AS_Clear)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 4.5, true, function AS_Next)
endfunction
